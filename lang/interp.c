#include "lang.h"
#include "ast.h"
#include "console.h"
#include "fs.h"
#include "heap.h"
#include "input.h"
#include "kstring.h"
#include "lexer.h"
#include "parser.h"
#include "timer.h"
#include "value.h"

#define MAX_BINDINGS 64
#define MAX_PARAMS 8
#define MAX_ARGS 16
#define MAX_CALL_DEPTH 32

typedef struct {
    char name[40];
    Value value;
    int used;
} Binding;

typedef struct {
    Binding items[MAX_BINDINGS];
    int count;
} Scope;

typedef struct Func {
    char name[48];
    int param_count;
    char params[MAX_PARAMS][40];
    NodeList *body;
    struct Func *next;
} Func;

typedef struct {
    Scope locals;
    int is_function;
} Frame;

typedef enum {
    X_OK,
    X_BREAK,
    X_CONTINUE,
    X_RETURN,
    X_ERROR
} XStatus;

typedef Value (*BuiltinFn)(Value *args, int argc, int line);

typedef struct {
    const char *name;
    BuiltinFn fn;
} Builtin;

static Scope g_globals;
static Func *g_functions;
static char g_error[256];
static int g_error_line;
static int g_call_depth;
static Value g_return_value;
static u32 g_random_state;

static Value eval(Node *node, Frame *frame);
static XStatus exec_block(NodeList *body, Frame *frame);
static const Builtin *find_builtin(const char *name);
static Value builtin_extreme_max(Value *args, int argc, int line);
static Value builtin_extreme_min(Value *args, int argc, int line);
static XStatus exec_stmt(Node *node, Frame *frame);

/* ------------------------------------------------------------ 错误喵 */

static void set_error(int line, const char *message) {
    if (g_error[0] != '\0') {
        return;
    }
    kstrncpy(g_error, message, sizeof(g_error) - 1);
    g_error[sizeof(g_error) - 1] = '\0';
    g_error_line = line;
}

static void errorf(int line, const char *fmt, ...) {
    char buffer[192];
    __builtin_va_list ap;
    if (g_error[0] != '\0') {
        return;
    }
    __builtin_va_start(ap, fmt);
    kvsnprintf(buffer, sizeof(buffer), fmt, ap);
    __builtin_va_end(ap);
    set_error(line, buffer);
}

/* ------------------------------------------------------------ 作用域喵 */

static void scope_clear(Scope *scope) {
    int i;
    for (i = 0; i < scope->count; i++) {
        if (scope->items[i].used) {
            v_release(scope->items[i].value);
            scope->items[i].used = 0;
        }
    }
    scope->count = 0;
}

static int scope_define(Scope *scope, const char *name, Value value, int line) {
    int i;
    if (kstrlen(name) >= 40) {
        errorf(line, "名字太长了喵：%s", name);
        return 0;
    }
    for (i = 0; i < scope->count; i++) {
        if (scope->items[i].used && kstrcmp(scope->items[i].name, name) == 0) {
            Value fresh = v_ref(value);
            v_release(scope->items[i].value);
            scope->items[i].value = fresh;
            return 1;
        }
    }
    if (scope->count >= MAX_BINDINGS) {
        errorf(line, "变量太多了喵，猫窝装不下喵");
        return 0;
    }
    i = scope->count++;
    kstrncpy(scope->items[i].name, name, 39);
    scope->items[i].name[39] = '\0';
    scope->items[i].value = v_ref(value);
    scope->items[i].used = 1;
    return 1;
}

static int scope_get_local(Scope *scope, const char *name, Value *out) {
    int i;
    for (i = 0; i < scope->count; i++) {
        if (scope->items[i].used && kstrcmp(scope->items[i].name, name) == 0) {
            *out = scope->items[i].value;
            return 1;
        }
    }
    return 0;
}

static int scope_get(Frame *frame, const char *name, Value *out) {
    if (frame->is_function && scope_get_local(&frame->locals, name, out)) {
        return 1;
    }
    return scope_get_local(&g_globals, name, out);
}

static int scope_set(Frame *frame, const char *name, Value value, int line) {
    int i;
    if (frame->is_function) {
        for (i = 0; i < frame->locals.count; i++) {
            if (frame->locals.items[i].used &&
                kstrcmp(frame->locals.items[i].name, name) == 0) {
                Value fresh = v_ref(value);
                v_release(frame->locals.items[i].value);
                frame->locals.items[i].value = fresh;
                return 1;
            }
        }
    }
    for (i = 0; i < g_globals.count; i++) {
        if (g_globals.items[i].used && kstrcmp(g_globals.items[i].name, name) == 0) {
            Value fresh = v_ref(value);
            v_release(g_globals.items[i].value);
            g_globals.items[i].value = fresh;
            return 1;
        }
    }
    errorf(line, "喵？变量「%s」还没记住过喵", name);
    return 0;
}

static int scope_define_here(Frame *frame, const char *name, Value value, int line) {
    if (frame->is_function) {
        return scope_define(&frame->locals, name, value, line);
    }
    return scope_define(&g_globals, name, value, line);
}

/* ------------------------------------------------------------ 工具喵 */

static int value_to_int(Value value, int *out, int line, const char *what) {
    if (value.type != VAL_INT) {
        errorf(line, "%s 要整数喵，你给了 %s 喵", what, v_type_name(value));
        return 0;
    }
    *out = value.as.integer;
    return 1;
}

static int value_to_name(Value value, const char **out, int line, const char *what) {
    if (value.type != VAL_STR) {
        errorf(line, "%s 要一段字喵，你给了 %s 喵", what, v_type_name(value));
        return 0;
    }
    *out = value.as.str->data;
    return 1;
}

static int str_compare(Str *a, Str *b) {
    u32 i;
    u32 n = a->len < b->len ? a->len : b->len;
    for (i = 0; i < n; i++) {
        int diff = (int)(u8)a->data[i] - (int)(u8)b->data[i];
        if (diff != 0) {
            return diff;
        }
    }
    if (a->len < b->len) return -1;
    if (a->len > b->len) return 1;
    return 0;
}

static int value_contains(Value haystack, Value needle, int line) {
    int i;
    if (haystack.type == VAL_STR) {
        if (needle.type != VAL_STR) {
            errorf(line, "在字里面找东西，找的也得是字喵");
            return 0;
        }
        return kcontains(haystack.as.str->data, needle.as.str->data);
    }
    if (haystack.type == VAL_LIST) {
        for (i = 0; i < haystack.as.list->len; i++) {
            if (v_equal(haystack.as.list->items[i], needle)) {
                return 1;
            }
        }
        return 0;
    }
    if (haystack.type == VAL_DICT) {
        for (i = 0; i < haystack.as.dict->len; i++) {
            if (v_equal(haystack.as.dict->entries[i].key, needle)) {
                return 1;
            }
        }
        return 0;
    }
    errorf(line, "%s 里面不能找东西喵", v_type_name(haystack));
    return 0;
}

static int dict_key_ok(Value key, int line) {
    if (key.type == VAL_LIST || key.type == VAL_DICT || key.type == VAL_NIL) {
        errorf(line, "字典的键不能是 %s 喵", v_type_name(key));
        return 0;
    }
    return 1;
}

static Value eval_string(Node *node, Frame *frame) {
    Buf out;
    const char *s = node->u.text;
    int i = 0;

    buf_init(&out);
    while (s[i] != '\0') {
        char c = s[i];
        if (c == '\\' && s[i + 1] != '\0') {
            char n = s[i + 1];
            if (n == 'n') buf_putc(&out, '\n');
            else if (n == 't') buf_putc(&out, '\t');
            else if (n == 'r') buf_putc(&out, '\r');
            else if (n == '\\') buf_putc(&out, '\\');
            else if (n == '"') buf_putc(&out, '"');
            else if (n == '\'') buf_putc(&out, '\'');
            else if (n == '{') buf_putc(&out, '{');
            else if (n == '}') buf_putc(&out, '}');
            else buf_putc(&out, n);
            i += 2;
            continue;
        }
        if (c == '{') {
            int j = i + 1;
            char name[48];
            int nlen = 0;
            Value value;
            Buf part;
            while (s[j] != '\0' && s[j] != '}') {
                if (nlen < 47) {
                    name[nlen++] = s[j];
                }
                j++;
            }
            if (s[j] != '}') {
                errorf(node->line, "字符串里的 { 没有关上喵");
                buf_free(&out);
                return v_nil();
            }
            name[nlen] = '\0';
            ktrim(name);
            if (nlen == 0) {
                errorf(node->line, "字符串的 {} 里要写变量名喵");
                buf_free(&out);
                return v_nil();
            }
            if (!scope_get(frame, name, &value)) {
                errorf(node->line, "字符串里的变量「%s」还没记住喵", name);
                buf_free(&out);
                return v_nil();
            }
            buf_init(&part);
            v_render(&part, value, 0);
            if (part.data != NULL) {
                buf_putn(&out, part.data, part.len);
            }
            buf_free(&part);
            i = j + 1;
            continue;
        }
        if (c == '}') {
            errorf(node->line, "字符串里多了一个 } 喵，要写真的花括号请用 \\} 喵");
            buf_free(&out);
            return v_nil();
        }
        buf_putc(&out, c);
        i++;
    }
    return v_str_take(buf_take(&out));
}

/* ------------------------------------------------------------ 表达式喵 */

static Value eval_unary(Node *node, Frame *frame) {
    Value value = eval(node->u.unary.operand, frame);
    Value result;

    if (g_error[0] != '\0') {
        v_release(value);
        return v_nil();
    }
    if (node->u.unary.op == B_NOT) {
        result = v_bool(!v_truthy(value));
    } else if (value.type != VAL_INT) {
        errorf(node->line, "正负号只能用在数字上喵，你给了 %s 喵", v_type_name(value));
        v_release(value);
        return v_nil();
    } else {
        result = v_int(node->u.unary.op == B_SUB ? -value.as.integer : value.as.integer);
    }
    v_release(value);
    return result;
}

static Value eval_binary(Node *node, Frame *frame) {
    BinOp op = node->u.binary.op;
    Value left;
    Value right;
    Value result = v_nil();

    left = eval(node->u.binary.left, frame);
    if (g_error[0] != '\0') {
        v_release(left);
        return v_nil();
    }
    right = eval(node->u.binary.right, frame);
    if (g_error[0] != '\0') {
        v_release(left);
        v_release(right);
        return v_nil();
    }

    if (op == B_EQ) {
        result = v_bool(v_equal(left, right));
    } else if (op == B_NE) {
        result = v_bool(!v_equal(left, right));
    } else if (op == B_ADD) {
        if (left.type == VAL_INT && right.type == VAL_INT) {
            result = v_int(left.as.integer + right.as.integer);
        } else if (left.type == VAL_STR && right.type == VAL_STR) {
            Str *str = str_concat(left.as.str, right.as.str);
            if (str == NULL) {
                errorf(node->line, "内存不够拼字了喵");
            } else {
                result.type = VAL_STR;
                result.as.str = str;
            }
        } else if (left.type == VAL_LIST && right.type == VAL_LIST) {
            int i;
            result = v_list();
            for (i = 0; i < left.as.list->len; i++) {
                list_push(result, left.as.list->items[i]);
            }
            for (i = 0; i < right.as.list->len; i++) {
                list_push(result, right.as.list->items[i]);
            }
        } else {
            errorf(node->line, "%s 和 %s 不能直接相加喵",
                   v_type_name(left), v_type_name(right));
        }
    } else if (op == B_LT || op == B_GT || op == B_LE || op == B_GE) {
        int cmp = 0;
        int ok = 0;
        if (left.type == VAL_INT && right.type == VAL_INT) {
            int a = left.as.integer;
            int b = right.as.integer;
            cmp = a < b ? -1 : (a > b ? 1 : 0);
            ok = 1;
        } else if (left.type == VAL_STR && right.type == VAL_STR) {
            cmp = str_compare(left.as.str, right.as.str);
            ok = 1;
        }
        if (!ok) {
            errorf(node->line, "%s 和 %s 没法比大小喵",
                   v_type_name(left), v_type_name(right));
        } else {
            result = v_bool(op == B_LT ? cmp < 0 :
                            op == B_GT ? cmp > 0 :
                            op == B_LE ? cmp <= 0 : cmp >= 0);
        }
    } else {
        int a;
        int b;
        if (!value_to_int(left, &a, node->line, "这个运算") ||
            !value_to_int(right, &b, node->line, "这个运算")) {
            v_release(left);
            v_release(right);
            return v_nil();
        }
        if ((op == B_DIV || op == B_IDIV || op == B_MOD) && b == 0) {
            errorf(node->line, "不能除以零喵");
        } else if (op == B_ADD) {
            result = v_int(a + b);
        } else if (op == B_SUB) {
            result = v_int(a - b);
        } else if (op == B_MUL) {
            result = v_int(a * b);
        } else if (op == B_DIV) {
            result = v_int(a / b);
        } else if (op == B_IDIV) {
            result = v_int(a / b);
        } else if (op == B_MOD) {
            result = v_int(a % b);
        } else if (op == B_POW) {
            int value = 1;
            int i;
            if (b < 0) {
                errorf(node->line, "喵OS 只有整数，负数次方算不出来喵");
            } else {
                for (i = 0; i < b; i++) {
                    value *= a;
                }
                result = v_int(value);
            }
        }
    }

    v_release(left);
    v_release(right);
    return result;
}

static Value eval_logical(Node *node, Frame *frame) {
    Value left = eval(node->u.logical.left, frame);
    int truth;
    if (g_error[0] != '\0') {
        v_release(left);
        return v_nil();
    }
    truth = v_truthy(left);
    v_release(left);
    if (node->u.logical.is_or) {
        if (truth) {
            return v_bool(1);
        }
    } else if (!truth) {
        return v_bool(0);
    }
    {
        Value right = eval(node->u.logical.right, frame);
        int result;
        if (g_error[0] != '\0') {
            v_release(right);
            return v_nil();
        }
        result = v_truthy(right);
        v_release(right);
        return v_bool(result);
    }
}

static Value eval_index(Node *node, Frame *frame) {
    Value object = eval(node->u.index.object, frame);
    Value index;
    Value result = v_nil();

    if (g_error[0] != '\0') {
        v_release(object);
        return v_nil();
    }
    index = eval(node->u.index.index, frame);
    if (g_error[0] != '\0') {
        v_release(object);
        v_release(index);
        return v_nil();
    }

    if (object.type == VAL_LIST) {
        int i;
        if (!value_to_int(index, &i, node->line, "列表下标")) {
            v_release(object);
            v_release(index);
            return v_nil();
        }
        if (!list_get_value(object, i, &result)) {
            errorf(node->line, "列表里没有第 %d 个东西喵", i);
        } else {
            v_ref(result);
        }
    } else if (object.type == VAL_STR) {
        int i;
        int count = (int)str_char_len(object.as.str);
        if (!value_to_int(index, &i, node->line, "字的下标")) {
            v_release(object);
            v_release(index);
            return v_nil();
        }
        if (i < 0) {
            i = count + i;
        }
        if (i < 0 || i >= count) {
            errorf(node->line, "字里没有第 %d 个字喵", i);
        } else {
            result = v_char_at(object.as.str, i);
        }
    } else if (object.type == VAL_DICT) {
        if (!dict_get_value(object, index, &result)) {
            errorf(node->line, "字典里没有这个键喵");
        } else {
            v_ref(result);
        }
    } else {
        errorf(node->line, "%s 不能用下标喵", v_type_name(object));
    }

    v_release(object);
    v_release(index);
    return result;
}

static Func *find_func(const char *name) {
    Func *fn;
    for (fn = g_functions; fn != NULL; fn = fn->next) {
        if (kstrcmp(fn->name, name) == 0) {
            return fn;
        }
    }
    return NULL;
}

static Value call_user(Func *fn, Value *args, int argc, int line, Frame *caller);

static Value eval_call(Node *node, Frame *frame) {
    Value args[MAX_ARGS];
    int argc = 0;
    NodeList *item;
    const char *name;
    Value result = v_nil();

    if (node->u.call.callee->type != N_VAR) {
        errorf(node->line, "只能调用有名字的喵法喵");
        return v_nil();
    }
    name = node->u.call.callee->u.text;

    for (item = node->u.call.args; item != NULL; item = item->next) {
        if (argc >= MAX_ARGS) {
            errorf(node->line, "参数太多啦喵");
            break;
        }
        args[argc] = eval(item->node, frame);
        if (g_error[0] != '\0') {
            break;
        }
        argc++;
    }

    if (g_error[0] == '\0') {
        Func *fn = find_func(name);
        if (fn != NULL) {
            result = call_user(fn, args, argc, node->line, frame);
        } else {
            const Builtin *builtin = find_builtin(name);
            if (builtin == NULL) {
                errorf(node->line, "喵？没有叫「%s」的喵法喵", name);
            } else {
                result = builtin->fn(args, argc, node->line);
            }
        }
    }

    {
        int i;
        for (i = 0; i < argc; i++) {
            v_release(args[i]);
        }
    }
    return result;
}

static Value eval(Node *node, Frame *frame) {
    Value result = v_nil();
    if (node == NULL || g_error[0] != '\0') {
        return v_nil();
    }

    switch (node->type) {
        case N_NUM:
            return v_int(node->u.number);
        case N_STR:
            return eval_string(node, frame);
        case N_BOOL:
            return v_bool(node->u.boolean);
        case N_NIL:
            return v_nil();
        case N_VAR:
            if (!scope_get(frame, node->u.text, &result)) {
                errorf(node->line, "喵？变量「%s」还没记住过喵", node->u.text);
                return v_nil();
            }
            return v_ref(result);
        case N_LIST: {
            NodeList *item;
            result = v_list();
            for (item = node->u.list.items; item != NULL; item = item->next) {
                Value value = eval(item->node, frame);
                if (g_error[0] != '\0') {
                    v_release(value);
                    v_release(result);
                    return v_nil();
                }
                list_push(result, value);
                v_release(value);
            }
            return result;
        }
        case N_DICT: {
            int i;
            result = v_dict();
            for (i = 0; i < node->u.dict.count; i++) {
                Value key = eval(node->u.dict.pairs[i].key, frame);
                Value value;
                if (g_error[0] != '\0') {
                    v_release(key);
                    v_release(result);
                    return v_nil();
                }
                if (!dict_key_ok(key, node->line)) {
                    v_release(key);
                    v_release(result);
                    return v_nil();
                }
                value = eval(node->u.dict.pairs[i].value, frame);
                if (g_error[0] != '\0') {
                    v_release(key);
                    v_release(value);
                    v_release(result);
                    return v_nil();
                }
                dict_set(result, key, value);
                v_release(key);
                v_release(value);
            }
            return result;
        }
        case N_UNARY:
            return eval_unary(node, frame);
        case N_BINARY:
            return eval_binary(node, frame);
        case N_LOGICAL:
            return eval_logical(node, frame);
        case N_IN: {
            Value needle = eval(node->u.in.needle, frame);
            Value haystack;
            int found;
            if (g_error[0] != '\0') {
                v_release(needle);
                return v_nil();
            }
            haystack = eval(node->u.in.haystack, frame);
            if (g_error[0] != '\0') {
                v_release(needle);
                v_release(haystack);
                return v_nil();
            }
            found = value_contains(haystack, needle, node->line);
            v_release(needle);
            v_release(haystack);
            return v_bool(found);
        }
        case N_INDEX:
            return eval_index(node, frame);
        case N_CALL:
            return eval_call(node, frame);
        default:
            errorf(node->line, "喵？猫不会算这个表达式喵");
            return v_nil();
    }
}

/* ------------------------------------------------------------ 语句喵 */

static XStatus exec_print(Node *node, Frame *frame) {
    NodeList *item;
    int first = 1;
    for (item = node->u.print.values; item != NULL; item = item->next) {
        Value value = eval(item->node, frame);
        if (g_error[0] != '\0') {
            v_release(value);
            return X_ERROR;
        }
        if (!first) {
            console_putc(' ');
        }
        v_print(value);
        v_release(value);
        first = 0;
    }
    console_putc('\n');
    return X_OK;
}

static XStatus exec_if(Node *node, Frame *frame) {
    Branch *branch;
    for (branch = node->u.ifs.branches; branch != NULL; branch = branch->next) {
        Value cond = eval(branch->cond, frame);
        int truth;
        if (g_error[0] != '\0') {
            v_release(cond);
            return X_ERROR;
        }
        truth = v_truthy(cond);
        v_release(cond);
        if (truth) {
            return exec_block(branch->body, frame);
        }
    }
    if (node->u.ifs.else_body != NULL) {
        return exec_block(node->u.ifs.else_body, frame);
    }
    return X_OK;
}

static XStatus exec_while(Node *node, Frame *frame) {
    for (;;) {
        Value cond = eval(node->u.loop.cond, frame);
        int truth;
        XStatus status;
        if (g_error[0] != '\0') {
            v_release(cond);
            return X_ERROR;
        }
        truth = v_truthy(cond);
        v_release(cond);
        if (!truth) {
            break;
        }
        status = exec_block(node->u.loop.body, frame);
        if (status == X_BREAK) {
            break;
        }
        if (status == X_CONTINUE) {
            continue;
        }
        if (status != X_OK) {
            return status;
        }
    }
    return X_OK;
}

static XStatus exec_foreach(Node *node, Frame *frame) {
    Value iterable = eval(node->u.foreach.iterable, frame);
    XStatus status = X_OK;
    int i;

    if (g_error[0] != '\0') {
        v_release(iterable);
        return X_ERROR;
    }

    if (iterable.type == VAL_LIST) {
        for (i = 0; i < iterable.as.list->len; i++) {
            Value item = iterable.as.list->items[i];
            XStatus body_status;
            if (!scope_define_here(frame, node->u.foreach.name, item, node->line)) {
                status = X_ERROR;
                break;
            }
            body_status = exec_block(node->u.foreach.body, frame);
            if (body_status == X_BREAK) break;
            if (body_status == X_CONTINUE) continue;
            if (body_status != X_OK) {
                status = body_status;
                break;
            }
        }
    } else if (iterable.type == VAL_DICT) {
        for (i = 0; i < iterable.as.dict->len; i++) {
            Value key = iterable.as.dict->entries[i].key;
            XStatus body_status;
            if (!scope_define_here(frame, node->u.foreach.name, key, node->line)) {
                status = X_ERROR;
                break;
            }
            body_status = exec_block(node->u.foreach.body, frame);
            if (body_status == X_BREAK) break;
            if (body_status == X_CONTINUE) continue;
            if (body_status != X_OK) {
                status = body_status;
                break;
            }
        }
    } else if (iterable.type == VAL_STR) {
        u32 pos = 0;
        while (pos < iterable.as.str->len) {
            u32 start = pos;
            u32 len = 1;
            Value ch;
            XStatus body_status;
            u8 c = (u8)iterable.as.str->data[pos];
            if ((c & 0x80) == 0) len = 1;
            else if ((c & 0xE0) == 0xC0) len = 2;
            else if ((c & 0xF0) == 0xE0) len = 3;
            else if ((c & 0xF8) == 0xF0) len = 4;
            if (start + len > iterable.as.str->len) len = 1;
            ch = v_substr(iterable.as.str, start, len);
            pos += len;
            if (!scope_define_here(frame, node->u.foreach.name, ch, node->line)) {
                v_release(ch);
                status = X_ERROR;
                break;
            }
            v_release(ch);
            body_status = exec_block(node->u.foreach.body, frame);
            if (body_status == X_BREAK) break;
            if (body_status == X_CONTINUE) continue;
            if (body_status != X_OK) {
                status = body_status;
                break;
            }
        }
    } else {
        errorf(node->line, "%s 不能拿来一个个喵", v_type_name(iterable));
        status = X_ERROR;
    }

    v_release(iterable);
    return status;
}

static XStatus exec_repeat(Node *node, Frame *frame) {
    Value count_value = eval(node->u.repeat.count, frame);
    int count;
    int i;

    if (g_error[0] != '\0') {
        v_release(count_value);
        return X_ERROR;
    }
    if (!value_to_int(count_value, &count, node->line, "重复次数")) {
        v_release(count_value);
        return X_ERROR;
    }
    v_release(count_value);
    if (count < 0) {
        errorf(node->line, "重复次数不能是负数喵");
        return X_ERROR;
    }
    if (count > 1000000) {
        errorf(node->line, "重复次数太多啦，猫数不过来喵");
        return X_ERROR;
    }

    for (i = 1; i <= count; i++) {
        XStatus status;
        Value n = v_int(i);
        if (!scope_define_here(frame, "次数", n, node->line) ||
            !scope_define_here(frame, "i", n, node->line)) {
            v_release(n);
            return X_ERROR;
        }
        v_release(n);
        status = exec_block(node->u.repeat.body, frame);
        if (status == X_BREAK) break;
        if (status == X_CONTINUE) continue;
        if (status != X_OK) return status;
    }
    return X_OK;
}

static XStatus exec_func(Node *node, Frame *frame) {
    Func *fn = (Func *)kmalloc(sizeof(Func));
    int i;
    (void)frame;
    if (fn == NULL) {
        errorf(node->line, "内存不够放下这个喵法喵");
        return X_ERROR;
    }
    kmemset(fn, 0, sizeof(Func));
    kstrncpy(fn->name, node->u.func.name, sizeof(fn->name) - 1);
    fn->name[sizeof(fn->name) - 1] = '\0';
    fn->param_count = node->u.func.param_count;
    for (i = 0; i < fn->param_count; i++) {
        kstrncpy(fn->params[i], node->u.func.params[i], 39);
        fn->params[i][39] = '\0';
    }
    fn->body = node->u.func.body;
    fn->next = g_functions;
    g_functions = fn;
    return X_OK;
}

static XStatus exec_assign(Node *node, Frame *frame) {
    Value value = eval(node->u.assign.value, frame);
    Node *target = node->u.assign.target;

    if (g_error[0] != '\0') {
        v_release(value);
        return X_ERROR;
    }

    if (target->type == N_VAR) {
        if (!scope_set(frame, target->u.text, value, target->line)) {
            v_release(value);
            return X_ERROR;
        }
    } else if (target->type == N_INDEX) {
        Value object = eval(target->u.index.object, frame);
        Value index;
        if (g_error[0] != '\0') {
            v_release(value);
            v_release(object);
            return X_ERROR;
        }
        index = eval(target->u.index.index, frame);
        if (g_error[0] != '\0') {
            v_release(value);
            v_release(object);
            v_release(index);
            return X_ERROR;
        }
        if (object.type == VAL_LIST) {
            int i;
            if (!value_to_int(index, &i, target->line, "列表下标")) {
                v_release(value);
                v_release(object);
                v_release(index);
                return X_ERROR;
            }
            if (!list_set(object, i, value)) {
                errorf(target->line, "列表里没有第 %d 个东西喵", i);
                v_release(value);
                v_release(object);
                v_release(index);
                return X_ERROR;
            }
        } else if (object.type == VAL_DICT) {
            if (!dict_key_ok(index, target->line)) {
                v_release(value);
                v_release(object);
                v_release(index);
                return X_ERROR;
            }
            dict_set(object, index, value);
        } else {
            errorf(target->line, "%s 不能用下标赋值喵", v_type_name(object));
            v_release(value);
            v_release(object);
            v_release(index);
            return X_ERROR;
        }
        v_release(object);
        v_release(index);
    }

    v_release(value);
    return X_OK;
}

static XStatus exec_stmt(Node *node, Frame *frame) {
    if (g_error[0] != '\0') {
        return X_ERROR;
    }

    switch (node->type) {
        case N_PASS:
            return X_OK;
        case N_LET: {
            Value value = eval(node->u.let.value, frame);
            XStatus status;
            if (g_error[0] != '\0') {
                v_release(value);
                return X_ERROR;
            }
            status = scope_define_here(frame, node->u.let.name, value, node->line)
                         ? X_OK : X_ERROR;
            v_release(value);
            return status;
        }
        case N_ASSIGN:
            return exec_assign(node, frame);
        case N_PRINT:
            return exec_print(node, frame);
        case N_IF:
            return exec_if(node, frame);
        case N_WHILE:
            return exec_while(node, frame);
        case N_FOREACH:
            return exec_foreach(node, frame);
        case N_REPEAT:
            return exec_repeat(node, frame);
        case N_FUNC:
            return exec_func(node, frame);
        case N_RETURN: {
            Value value = v_nil();
            if (!frame->is_function) {
                errorf(node->line, "回 只能写在喵法里面喵");
                return X_ERROR;
            }
            if (node->u.ret.value != NULL) {
                value = eval(node->u.ret.value, frame);
                if (g_error[0] != '\0') {
                    v_release(value);
                    return X_ERROR;
                }
            }
            v_release(g_return_value);
            g_return_value = value;
            return X_RETURN;
        }
        case N_BREAK:
            return X_BREAK;
        case N_CONTINUE:
            return X_CONTINUE;
        case N_EXPR: {
            Value value = eval(node->u.expr.expr, frame);
            v_release(value);
            return g_error[0] == '\0' ? X_OK : X_ERROR;
        }
        default:
            errorf(node->line, "喵？猫不会执行这句话喵");
            return X_ERROR;
    }
}

static XStatus exec_block(NodeList *body, Frame *frame) {
    NodeList *item;
    for (item = body; item != NULL; item = item->next) {
        XStatus status = exec_stmt(item->node, frame);
        if (status != X_OK) {
            return status;
        }
    }
    return X_OK;
}

/* ------------------------------------------------------------ 函数调用喵 */

static Value call_user(Func *fn, Value *args, int argc, int line, Frame *caller) {
    Frame *frame;
    int i;
    XStatus status;
    Value result = v_nil();
    (void)caller;

    if (argc != fn->param_count) {
        errorf(line, "喵法「%s」要 %d 个参数，你给了 %d 个喵",
               fn->name, fn->param_count, argc);
        return v_nil();
    }
    if (g_call_depth >= MAX_CALL_DEPTH) {
        errorf(line, "喵呜！递归太深了，猫脑袋转不动了喵");
        return v_nil();
    }

    frame = (Frame *)kmalloc(sizeof(Frame));
    if (frame == NULL) {
        errorf(line, "内存不够开一个新的猫窝喵");
        return v_nil();
    }
    kmemset(frame, 0, sizeof(Frame));
    frame->is_function = 1;

    for (i = 0; i < argc; i++) {
        if (!scope_define(&frame->locals, fn->params[i], args[i], line)) {
            scope_clear(&frame->locals);
            kfree(frame);
            return v_nil();
        }
    }

    g_call_depth++;
    status = exec_block(fn->body, frame);
    g_call_depth--;

    if (status == X_RETURN) {
        result = g_return_value;
        g_return_value = v_nil();
    } else if (status == X_BREAK || status == X_CONTINUE) {
        errorf(line, "停/继续 不能从喵法里蹦出去喵");
    }

    scope_clear(&frame->locals);
    kfree(frame);
    return result;
}

/* ------------------------------------------------------------ 内置喵法喵 */

static Value builtin_len(Value *args, int argc, int line) {
    if (argc != 1) {
        errorf(line, "长 要 1 个参数喵");
        return v_nil();
    }
    if (args[0].type == VAL_STR) return v_int((int)str_char_len(args[0].as.str));
    if (args[0].type == VAL_LIST) return v_int(args[0].as.list->len);
    if (args[0].type == VAL_DICT) return v_int(args[0].as.dict->len);
    errorf(line, "%s 没有长度喵", v_type_name(args[0]));
    return v_nil();
}

static int parse_int_strict(const char *s, int *out) {
    int sign = 1;
    int value = 0;
    int digits = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s - '0');
        s++;
        digits++;
    }
    while (*s == ' ' || *s == '\t') s++;
    if (*s != '\0' || digits == 0) {
        return 0;
    }
    *out = value * sign;
    return 1;
}

static Value builtin_int(Value *args, int argc, int line) {
    if (argc != 1) {
        errorf(line, "整 要 1 个参数喵");
        return v_nil();
    }
    if (args[0].type == VAL_INT) return v_int(args[0].as.integer);
    if (args[0].type == VAL_BOOL) return v_int(args[0].as.boolean);
    if (args[0].type == VAL_STR) {
        int value;
        if (!parse_int_strict(args[0].as.str->data, &value)) {
            errorf(line, "「%s」不像整数喵", args[0].as.str->data);
            return v_nil();
        }
        return v_int(value);
    }
    errorf(line, "%s 变不成整数喵", v_type_name(args[0]));
    return v_nil();
}

static Value builtin_str(Value *args, int argc, int line) {
    if (argc != 1) {
        errorf(line, "字 要 1 个参数喵");
        return v_nil();
    }
    return v_str_take(v_to_cstr(args[0]));
}

static Value builtin_type(Value *args, int argc, int line) {
    if (argc != 1) {
        errorf(line, "类型 要 1 个参数喵");
        return v_nil();
    }
    return v_str(v_type_name(args[0]));
}

static Value builtin_range(Value *args, int argc, int line) {
    int start = 0;
    int stop;
    int step = 1;
    int i;
    Value list;

    if (argc < 1 || argc > 3) {
        errorf(line, "范围 要 1 到 3 个参数喵");
        return v_nil();
    }
    if (!value_to_int(args[0], &stop, line, "范围")) return v_nil();
    if (argc >= 2) {
        start = stop;
        if (!value_to_int(args[1], &stop, line, "范围")) return v_nil();
    }
    if (argc >= 3) {
        if (!value_to_int(args[2], &step, line, "范围")) return v_nil();
    }
    if (step == 0) {
        errorf(line, "范围的步子不能是 0 喵");
        return v_nil();
    }
    list = v_list();
    for (i = start; step > 0 ? i < stop : i > stop; i += step) {
        Value value = v_int(i);
        list_push(list, value);
        v_release(value);
        if (list.as.list->len > 10000) {
            errorf(line, "范围太大啦喵");
            v_release(list);
            return v_nil();
        }
    }
    return list;
}

static Value builtin_push(Value *args, int argc, int line) {
    if (argc != 2 || args[0].type != VAL_LIST) {
        errorf(line, "推 要一个列表和一个值喵");
        return v_nil();
    }
    list_push(args[0], args[1]);
    return v_ref(args[0]);
}

static Value builtin_pop(Value *args, int argc, int line) {
    if (argc != 1 || args[0].type != VAL_LIST) {
        errorf(line, "弹 要一个列表喵");
        return v_nil();
    }
    if (args[0].as.list->len == 0) {
        errorf(line, "列表空空的，弹不出东西喵");
        return v_nil();
    }
    return list_pop(args[0]);
}

static Value builtin_insert(Value *args, int argc, int line) {
    int index;
    if (argc != 3 || args[0].type != VAL_LIST) {
        errorf(line, "插 要一个列表、下标和值喵");
        return v_nil();
    }
    if (!value_to_int(args[1], &index, line, "插入下标")) return v_nil();
    if (!list_insert(args[0], index, args[2])) {
        errorf(line, "插入位置越界了喵");
        return v_nil();
    }
    return v_ref(args[0]);
}

static Value builtin_remove(Value *args, int argc, int line) {
    if (argc != 2) {
        errorf(line, "删 要两个参数喵");
        return v_nil();
    }
    if (args[0].type == VAL_LIST) {
        int index;
        Value removed;
        if (!value_to_int(args[1], &index, line, "删除下标")) return v_nil();
        if (!list_remove(args[0], index, &removed)) {
            errorf(line, "删除位置越界了喵");
            return v_nil();
        }
        return removed;
    }
    if (args[0].type == VAL_DICT) {
        Value removed;
        if (!dict_remove(args[0], args[1], &removed)) {
            errorf(line, "字典里没有这个键喵");
            return v_nil();
        }
        return removed;
    }
    errorf(line, "%s 不能删东西喵", v_type_name(args[0]));
    return v_nil();
}

static int compare_values(Value a, Value b) {
    if (a.type == VAL_INT && b.type == VAL_INT) {
        return a.as.integer < b.as.integer ? -1 : (a.as.integer > b.as.integer ? 1 : 0);
    }
    if (a.type == VAL_STR && b.type == VAL_STR) {
        return str_compare(a.as.str, b.as.str);
    }
    return 0;
}

static Value builtin_sort(Value *args, int argc, int line) {
    Value copy;
    int i;
    int j;
    if (argc != 1 || args[0].type != VAL_LIST) {
        errorf(line, "排 要一个列表喵");
        return v_nil();
    }
    if (args[0].as.list->len > 0) {
        ValueType kind = args[0].as.list->items[0].type;
        if (kind != VAL_INT && kind != VAL_STR) {
            errorf(line, "排 只给数字或者字排队喵");
            return v_nil();
        }
        for (i = 1; i < args[0].as.list->len; i++) {
            if (args[0].as.list->items[i].type != kind) {
                errorf(line, "排 的列表里类型要一样喵");
                return v_nil();
            }
        }
    }
    copy = v_list();
    for (i = 0; i < args[0].as.list->len; i++) {
        list_push(copy, args[0].as.list->items[i]);
    }
    for (i = 0; i < copy.as.list->len; i++) {
        for (j = 0; j + 1 < copy.as.list->len - i; j++) {
            if (compare_values(copy.as.list->items[j], copy.as.list->items[j + 1]) > 0) {
                Value tmp = copy.as.list->items[j];
                copy.as.list->items[j] = copy.as.list->items[j + 1];
                copy.as.list->items[j + 1] = tmp;
            }
        }
    }
    return copy;
}

static Value builtin_reverse(Value *args, int argc, int line) {
    if (argc != 1) {
        errorf(line, "反 要一个参数喵");
        return v_nil();
    }
    if (args[0].type == VAL_LIST) {
        Value copy = v_list();
        int i;
        for (i = args[0].as.list->len - 1; i >= 0; i--) {
            list_push(copy, args[0].as.list->items[i]);
        }
        return copy;
    }
    if (args[0].type == VAL_STR) {
        Value reversed;
        reversed.type = VAL_STR;
        reversed.as.str = str_reverse_chars(args[0].as.str);
        return reversed;
    }
    errorf(line, "%s 没法反过来喵", v_type_name(args[0]));
    return v_nil();
}

static Value builtin_join(Value *args, int argc, int line) {
    Buf out;
    int i;
    if (argc < 1 || argc > 2 || args[0].type != VAL_LIST) {
        errorf(line, "合 要一个列表和一个可选胶水喵");
        return v_nil();
    }
    if (argc == 2 && args[1].type != VAL_STR) {
        errorf(line, "合 的胶水要是字喵");
        return v_nil();
    }
    buf_init(&out);
    for (i = 0; i < args[0].as.list->len; i++) {
        Value item = args[0].as.list->items[i];
        if (item.type != VAL_STR) {
            errorf(line, "合 里面都要是字喵");
            buf_free(&out);
            return v_nil();
        }
        if (i > 0 && argc == 2) {
            buf_putn(&out, args[1].as.str->data, args[1].as.str->len);
        }
        buf_putn(&out, item.as.str->data, item.as.str->len);
    }
    return v_str_take(buf_take(&out));
}

static Value builtin_split(Value *args, int argc, int line) {
    Value list;
    Str *text;
    Str *sep;
    u32 start = 0;
    u32 i;
    if (argc != 2 || args[0].type != VAL_STR || args[1].type != VAL_STR) {
        errorf(line, "切 要一段字和一把刀喵");
        return v_nil();
    }
    text = args[0].as.str;
    sep = args[1].as.str;
    if (sep->len == 0) {
        errorf(line, "切 的刀口不能是空字喵");
        return v_nil();
    }
    list = v_list();
    for (i = 0; i + sep->len <= text->len; ) {
        if (kstrncmp(text->data + i, sep->data, sep->len) == 0) {
            Value piece = v_substr(text, start, i - start);
            list_push(list, piece);
            v_release(piece);
            i += sep->len;
            start = i;
        } else {
            i++;
        }
    }
    {
        Value piece = v_substr(text, start, text->len - start);
        list_push(list, piece);
        v_release(piece);
    }
    return list;
}

static Value builtin_contains(Value *args, int argc, int line) {
    if (argc != 2) {
        errorf(line, "含 要两个参数喵");
        return v_nil();
    }
    return v_bool(value_contains(args[0], args[1], line));
}

static Value builtin_keys(Value *args, int argc, int line) {
    Value list;
    int i;
    if (argc != 1 || args[0].type != VAL_DICT) {
        errorf(line, "键 要一个字典喵");
        return v_nil();
    }
    list = v_list();
    for (i = 0; i < args[0].as.dict->len; i++) {
        list_push(list, args[0].as.dict->entries[i].key);
    }
    return list;
}

static Value builtin_values(Value *args, int argc, int line) {
    Value list;
    int i;
    if (argc != 1 || args[0].type != VAL_DICT) {
        errorf(line, "值 要一个字典喵");
        return v_nil();
    }
    list = v_list();
    for (i = 0; i < args[0].as.dict->len; i++) {
        list_push(list, args[0].as.dict->entries[i].value);
    }
    return list;
}

static Value builtin_sum(Value *args, int argc, int line) {
    int total = 0;
    int i;
    if (argc != 1 || args[0].type != VAL_LIST) {
        errorf(line, "和 要一个列表喵");
        return v_nil();
    }
    for (i = 0; i < args[0].as.list->len; i++) {
        if (args[0].as.list->items[i].type != VAL_INT) {
            errorf(line, "和 里面只能有数字喵");
            return v_nil();
        }
        total += args[0].as.list->items[i].as.integer;
    }
    return v_int(total);
}

static Value builtin_extreme(Value *args, int argc, int line, int want_max) {
    Value best;
    int i;
    if (argc != 1 || args[0].type != VAL_LIST) {
        errorf(line, "%s 要一个列表喵", want_max ? "最大" : "最小");
        return v_nil();
    }
    if (args[0].as.list->len == 0) {
        errorf(line, "%s 对空列表发呆喵", want_max ? "最大" : "最小");
        return v_nil();
    }
    best = args[0].as.list->items[0];
    for (i = 1; i < args[0].as.list->len; i++) {
        int cmp = compare_values(args[0].as.list->items[i], best);
        if ((want_max && cmp > 0) || (!want_max && cmp < 0)) {
            best = args[0].as.list->items[i];
        }
    }
    return v_ref(best);
}

static Value builtin_abs(Value *args, int argc, int line) {
    if (argc != 1 || args[0].type != VAL_INT) {
        errorf(line, "绝对值 要一个整数喵");
        return v_nil();
    }
    return v_int(args[0].as.integer < 0 ? -args[0].as.integer : args[0].as.integer);
}

static Value builtin_random(Value *args, int argc, int line) {
    int low;
    int high;
    if (argc != 2 ||
        !value_to_int(args[0], &low, line, "随机") ||
        !value_to_int(args[1], &high, line, "随机")) {
        return v_nil();
    }
    if (low > high) {
        int tmp = low;
        low = high;
        high = tmp;
    }
    g_random_state = g_random_state * 1664525u + 1013904223u + timer_ticks();
    return v_int(low + (int)(g_random_state % (u32)(high - low + 1)));
}

static Value builtin_time(Value *args, int argc, int line) {
    (void)args;
    (void)argc;
    (void)line;
    return v_int((int)timer_ticks());
}

static Value builtin_clear(Value *args, int argc, int line) {
    (void)args;
    (void)argc;
    (void)line;
    console_clear();
    return v_nil();
}

static Value builtin_readfile(Value *args, int argc, int line) {
    const char *name;
    const char *data;
    if (argc != 1 || !value_to_name(args[0], &name, line, "读文件")) {
        return v_nil();
    }
    data = fs_read(name);
    if (data == NULL) {
        errorf(line, "没有这个文件喵：%s", name);
        return v_nil();
    }
    return v_str(data);
}

static Value builtin_writefile(Value *args, int argc, int line) {
    const char *name;
    const char *data;
    if (argc != 2 || !value_to_name(args[0], &name, line, "写文件") ||
        !value_to_name(args[1], &data, line, "写文件")) {
        return v_nil();
    }
    return v_bool(fs_write(name, data, kstrlen(data)));
}

static Value builtin_listfiles(Value *args, int argc, int line) {
    Value list = v_list();
    int i;
    (void)args;
    (void)argc;
    (void)line;
    for (i = 0; i < fs_count(); i++) {
        Value name = v_str(fs_name_at(i));
        list_push(list, name);
        v_release(name);
    }
    return list;
}

static Value builtin_deletefile(Value *args, int argc, int line) {
    const char *name;
    if (argc != 1 || !value_to_name(args[0], &name, line, "删文件")) {
        return v_nil();
    }
    return v_bool(fs_delete(name));
}

static Value builtin_input(Value *args, int argc, int line) {
    char buffer[160];
    if (argc > 1) {
        errorf(line, "喵叫 最多一个提示喵");
        return v_nil();
    }
    if (argc == 1) {
        v_print(args[0]);
    }
    input_readline(buffer, sizeof(buffer), "");
    return v_str(buffer);
}

static const Builtin builtins[] = {
    {"长", builtin_len},
    {"整", builtin_int},
    {"字", builtin_str},
    {"类型", builtin_type},
    {"范围", builtin_range},
    {"推", builtin_push},
    {"弹", builtin_pop},
    {"插", builtin_insert},
    {"删", builtin_remove},
    {"排", builtin_sort},
    {"反", builtin_reverse},
    {"合", builtin_join},
    {"切", builtin_split},
    {"含", builtin_contains},
    {"键", builtin_keys},
    {"值", builtin_values},
    {"和", builtin_sum},
    {"最大", builtin_extreme_max},
    {"最小", builtin_extreme_min},
    {"绝对值", builtin_abs},
    {"随机", builtin_random},
    {"时间", builtin_time},
    {"清屏", builtin_clear},
    {"读文件", builtin_readfile},
    {"写文件", builtin_writefile},
    {"列文件", builtin_listfiles},
    {"删文件", builtin_deletefile},
    {"喵叫", builtin_input},
    {NULL, NULL}
};

static const Builtin *find_builtin(const char *name) {
    int i;
    for (i = 0; builtins[i].name != NULL; i++) {
        if (kstrcmp(builtins[i].name, name) == 0) {
            return &builtins[i];
        }
    }
    return NULL;
}

/* 两个薄包装，因为 builtins 表需要固定签名喵。 */
static Value builtin_extreme_max(Value *args, int argc, int line) {
    return builtin_extreme(args, argc, line, 1);
}

static Value builtin_extreme_min(Value *args, int argc, int line) {
    return builtin_extreme(args, argc, line, 0);
}

/* ------------------------------------------------------------ 对外接口喵 */

void lang_init(void) {
    kmemset(&g_globals, 0, sizeof(g_globals));
    g_functions = NULL;
    g_error[0] = '\0';
    g_error_line = 0;
    g_call_depth = 0;
    g_return_value = v_nil();
    g_random_state = 0x9E3779B9u;
}

LangResult lang_run(const char *source, const char *origin) {
    char parse_error[256];
    int parse_line = 0;
    int need_more = 0;
    NodeList *program;
    Frame frame;
    XStatus status;

    (void)origin;
    g_error[0] = '\0';
    g_error_line = 0;

    program = parse_source(source, parse_error, sizeof(parse_error),
                           &parse_line, &need_more);
    if (program == NULL) {
        set_error(parse_line, parse_error);
        return need_more ? LANG_NEED_MORE : LANG_PARSE_ERROR;
    }

    kmemset(&frame, 0, sizeof(frame));
    frame.is_function = 0;
    status = exec_block(program, &frame);
    scope_clear(&frame.locals);

    if (status == X_ERROR) {
        if (g_error[0] == '\0') {
            set_error(0, "喵？猫不知道哪里错了喵");
        }
        return LANG_RUNTIME_ERROR;
    }
    if (status == X_RETURN) {
        set_error(0, "回 只能写在喵法里面喵");
        v_release(g_return_value);
        g_return_value = v_nil();
        return LANG_RUNTIME_ERROR;
    }
    if (status == X_BREAK || status == X_CONTINUE) {
        set_error(0, "停/继续 只能用在循环里喵");
        return LANG_RUNTIME_ERROR;
    }
    return LANG_OK;
}

const char *lang_error(void) {
    return g_error;
}

int lang_error_line(void) {
    return g_error_line;
}

int lang_is_block_start(const char *line) {
    static const char *words[] = {
        "如果", "只要", "每个", "重复", "喵法", "不然", "不然如果",
        "if", "while", "for", "foreach", "repeat", "fn", "func",
        "function", "else", "elif", NULL
    };
    char first[32];
    int i = 0;
    int n = 0;
    const char *p = line;

    while (*p == ' ' || *p == '\t') p++;
    while (p[i] != '\0' && p[i] != ' ' && p[i] != '\t' &&
           p[i] != '(' && n < 31) {
        first[n++] = p[i++];
    }
    first[n] = '\0';
    for (i = 0; words[i] != NULL; i++) {
        if (kstrcmp(first, words[i]) == 0) {
            return 1;
        }
    }
    return 0;
}
