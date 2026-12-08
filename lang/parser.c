#include "parser.h"
#include "console.h"
#include "heap.h"
#include "kstring.h"
#include "lexer.h"

typedef struct {
    Token *tokens;
    int count;
    int pos;
    char error[256];
    int error_line;
    int need_more;
} Parser;

static Token *peek(Parser *p, int offset) {
    int index = p->pos + offset;
    if (index >= p->count) {
        index = p->count - 1;
    }
    return &p->tokens[index];
}

static Token *advance(Parser *p) {
    Token *token = &p->tokens[p->pos];
    if (p->pos < p->count - 1) {
        p->pos++;
    }
    return token;
}

static int at_type(Parser *p, TokenType type) {
    return peek(p, 0)->type == type;
}

static int at_op(Parser *p, Op op) {
    Token *t = peek(p, 0);
    return t->type == TK_OP && t->op == op;
}

static int at_kw(Parser *p, const char *word) {
    Token *t = peek(p, 0);
    return t->type == TK_IDENT && t->text != NULL && kstrcmp(t->text, word) == 0;
}

static int has_error(Parser *p) {
    return p->error[0] != '\0';
}

static void fail(Parser *p, int line, const char *message) {
    if (!has_error(p)) {
        kstrncpy(p->error, message, sizeof(p->error) - 1);
        p->error[sizeof(p->error) - 1] = '\0';
        p->error_line = line;
    }
}

static Node *node_new(NodeType type, int line) {
    Node *node = (Node *)kmalloc(sizeof(Node));
    if (node == NULL) {
        return NULL;
    }
    kmemset(node, 0, sizeof(Node));
    node->type = type;
    node->line = line;
    return node;
}

static void list_append(NodeList **head, NodeList ***tail, Node *node) {
    NodeList *item = (NodeList *)kmalloc(sizeof(NodeList));
    (void)head;
    if (item == NULL) {
        return;
    }
    item->node = node;
    item->next = NULL;
    **tail = item;
    *tail = &item->next;
}

static Node *parse_statement(Parser *p);

static int is_reserved(const char *name) {
    static const char *words[] = {
        "如果", "不然", "不然如果", "只要", "每个", "重复", "喵法",
        "回", "停", "继续", "记住", "说", "是", "变成", "在", "里",
        "次", "并且", "或者", "不", "真", "假", "喵无", "悄悄话", NULL
    };
    int i;
    for (i = 0; words[i] != NULL; i++) {
        if (kstrcmp(name, words[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static char *expect_name(Parser *p, const char *what) {
    Token *token = peek(p, 0);
    if (token->type != TK_IDENT) {
        fail(p, token->line, what);
        return NULL;
    }
    if (is_reserved(token->text)) {
        fail(p, token->line, "这个名字是喵言喵语的关键词喵");
        return NULL;
    }
    advance(p);
    return kstrdup(token->text);
}

static int end_line(Parser *p) {
    Token *token = peek(p, 0);
    if (token->type != TK_MEOW) {
        fail(p, token->line, "这句话没喵完喵（结尾要加 喵/meow）");
        return 0;
    }
    advance(p);
    if (at_type(p, TK_NEWLINE)) {
        advance(p);
    } else if (!at_type(p, TK_EOF)) {
        fail(p, token->line, "一行只能喵一句话喵");
        return 0;
    }
    return 1;
}

static NodeList *parse_suite(Parser *p) {
    NodeList *head = NULL;
    NodeList **tail = &head;

    if (!at_type(p, TK_INDENT)) {
        if (at_type(p, TK_EOF)) {
            p->need_more = 1;
        }
        fail(p, peek(p, 0)->line, "这里要缩进喵（下一行空 4 格）");
        return NULL;
    }
    advance(p);

    while (!at_type(p, TK_DEDENT) && !at_type(p, TK_EOF)) {
        Node *statement;
        int line = peek(p, 0)->line;
        if (at_type(p, TK_NEWLINE)) {
            advance(p);
            continue;
        }
        (void)line;
        statement = parse_statement(p);
        if (statement == NULL || has_error(p)) {
            return NULL;
        }
        list_append(&head, &tail, statement);
    }

    if (at_type(p, TK_DEDENT)) {
        advance(p);
    } else {
        p->need_more = 1;
        fail(p, peek(p, 0)->line, "代码块没有缩进完喵");
        return NULL;
    }
    if (head == NULL) {
        fail(p, peek(p, 0)->line, "代码块里空空的喵");
        return NULL;
    }
    return head;
}

static Node *parse_expression(Parser *p);

static Node *parse_primary(Parser *p) {
    Token *token = peek(p, 0);

    if (token->type == TK_NUMBER) {
        Node *node;
        advance(p);
        node = node_new(N_NUM, token->line);
        node->u.number = token->number;
        return node;
    }
    if (token->type == TK_STRING) {
        Node *node;
        advance(p);
        node = node_new(N_STR, token->line);
        node->u.text = kstrdup(token->text);
        return node;
    }
    if (token->type == TK_IDENT) {
        if (kstrcmp(token->text, "真") == 0) {
            Node *node;
            advance(p);
            node = node_new(N_BOOL, token->line);
            node->u.boolean = 1;
            return node;
        }
        if (kstrcmp(token->text, "假") == 0) {
            Node *node;
            advance(p);
            node = node_new(N_BOOL, token->line);
            node->u.boolean = 0;
            return node;
        }
        if (kstrcmp(token->text, "喵无") == 0) {
            advance(p);
            return node_new(N_NIL, token->line);
        }
        if (is_reserved(token->text)) {
            fail(p, token->line, "关键词不能拿来当值喵");
            return NULL;
        }
        {
            Node *node;
            advance(p);
            node = node_new(N_VAR, token->line);
            node->u.text = kstrdup(token->text);
            return node;
        }
    }
    if (token->type == TK_OP && token->op == OP_LPAREN) {
        Node *node;
        advance(p);
        node = parse_expression(p);
        if (node == NULL) {
            return NULL;
        }
        if (!at_op(p, OP_RPAREN)) {
            fail(p, peek(p, 0)->line, "这里少了一个右括号喵");
            return NULL;
        }
        advance(p);
        return node;
    }
    if (token->type == TK_OP && token->op == OP_LBRACKET) {
        Node *node = node_new(N_LIST, token->line);
        NodeList *head = NULL;
        NodeList **tail = &head;
        advance(p);
        if (!at_op(p, OP_RBRACKET)) {
            for (;;) {
                Node *item = parse_expression(p);
                if (item == NULL || has_error(p)) {
                    return NULL;
                }
                list_append(&head, &tail, item);
                if (at_op(p, OP_COMMA)) {
                    advance(p);
                    if (at_op(p, OP_RBRACKET)) {
                        break;
                    }
                    continue;
                }
                break;
            }
        }
        if (!at_op(p, OP_RBRACKET)) {
            fail(p, peek(p, 0)->line, "列表没有关上喵");
            return NULL;
        }
        advance(p);
        node->u.list.items = head;
        return node;
    }
    if (token->type == TK_OP && token->op == OP_LBRACE) {
        Node *node = node_new(N_DICT, token->line);
        advance(p);
        if (!at_op(p, OP_RBRACE)) {
            for (;;) {
                Node *key = parse_expression(p);
                Node *value;
                if (key == NULL || has_error(p)) {
                    return NULL;
                }
                if (!at_op(p, OP_COLON)) {
                    fail(p, peek(p, 0)->line, "字典的键和值之间要有一个冒号喵");
                    return NULL;
                }
                advance(p);
                value = parse_expression(p);
                if (value == NULL || has_error(p)) {
                    return NULL;
                }
                if (node->u.dict.count >= node->u.dict.cap) {
                    int cap = node->u.dict.cap == 0 ? 4 : node->u.dict.cap * 2;
                    node->u.dict.pairs = (DictPair *)krealloc(
                        node->u.dict.pairs, (u32)cap * (u32)sizeof(DictPair));
                    node->u.dict.cap = cap;
                }
                node->u.dict.pairs[node->u.dict.count].key = key;
                node->u.dict.pairs[node->u.dict.count].value = value;
                node->u.dict.count++;
                if (at_op(p, OP_COMMA)) {
                    advance(p);
                    if (at_op(p, OP_RBRACE)) {
                        break;
                    }
                    continue;
                }
                break;
            }
        }
        if (!at_op(p, OP_RBRACE)) {
            fail(p, peek(p, 0)->line, "字典没有关上喵");
            return NULL;
        }
        advance(p);
        return node;
    }

    fail(p, token->line, "这里应该是一个值喵");
    return NULL;
}

static Node *parse_postfix(Parser *p) {
    Node *expr = parse_primary(p);
    if (expr == NULL) {
        return NULL;
    }
    for (;;) {
        if (at_op(p, OP_LPAREN)) {
            Node *node;
            NodeList *args = NULL;
            NodeList **tail = &args;
            advance(p);
            if (!at_op(p, OP_RPAREN)) {
                for (;;) {
                    Node *arg = parse_expression(p);
                    if (arg == NULL || has_error(p)) {
                        return NULL;
                    }
                    list_append(&args, &tail, arg);
                    if (at_op(p, OP_COMMA)) {
                        advance(p);
                        if (at_op(p, OP_RPAREN)) {
                            break;
                        }
                        continue;
                    }
                    break;
                }
            }
            if (!at_op(p, OP_RPAREN)) {
                fail(p, peek(p, 0)->line, "函数调用少了一个右括号喵");
                return NULL;
            }
            advance(p);
            node = node_new(N_CALL, expr->line);
            node->u.call.callee = expr;
            node->u.call.args = args;
            expr = node;
        } else if (at_op(p, OP_LBRACKET)) {
            Node *node;
            Node *index;
            advance(p);
            index = parse_expression(p);
            if (index == NULL || has_error(p)) {
                return NULL;
            }
            if (!at_op(p, OP_RBRACKET)) {
                fail(p, peek(p, 0)->line, "下标少了一个右方括号喵");
                return NULL;
            }
            advance(p);
            node = node_new(N_INDEX, expr->line);
            node->u.index.object = expr;
            node->u.index.index = index;
            expr = node;
        } else {
            break;
        }
    }
    return expr;
}

static Node *parse_unary(Parser *p) {
    if (at_op(p, OP_MINUS) || at_op(p, OP_PLUS)) {
        Token *token = advance(p);
        Node *operand = parse_unary(p);
        Node *node;
        if (operand == NULL) {
            return NULL;
        }
        node = node_new(N_UNARY, token->line);
        node->u.unary.op = token->op == OP_MINUS ? B_SUB : B_ADD;
        node->u.unary.operand = operand;
        return node;
    }
    {
        Node *left = parse_postfix(p);
        if (left != NULL && at_op(p, OP_POW)) {
            Token *token = advance(p);
            Node *right = parse_unary(p);
            Node *node;
            if (right == NULL) {
                return NULL;
            }
            node = node_new(N_BINARY, token->line);
            node->u.binary.op = B_POW;
            node->u.binary.left = left;
            node->u.binary.right = right;
            return node;
        }
        return left;
    }
}

static BinOp token_binop(Op op) {
    switch (op) {
        case OP_PLUS: return B_ADD;
        case OP_MINUS: return B_SUB;
        case OP_STAR: return B_MUL;
        case OP_SLASH: return B_DIV;
        case OP_SLASH2: return B_IDIV;
        case OP_PERCENT: return B_MOD;
        case OP_POW: return B_POW;
        case OP_EQ: return B_EQ;
        case OP_NE: return B_NE;
        case OP_LT: return B_LT;
        case OP_GT: return B_GT;
        case OP_LE: return B_LE;
        case OP_GE: return B_GE;
        default: return B_ADD;
    }
}

static Node *binary_node(BinOp op, Node *left, Node *right, int line) {
    Node *node = node_new(N_BINARY, line);
    if (node == NULL) {
        return NULL;
    }
    node->u.binary.op = op;
    node->u.binary.left = left;
    node->u.binary.right = right;
    return node;
}

static Node *parse_mul(Parser *p) {
    Node *left = parse_unary(p);
    if (left == NULL) {
        return NULL;
    }
    while (at_op(p, OP_STAR) || at_op(p, OP_SLASH) ||
           at_op(p, OP_SLASH2) || at_op(p, OP_PERCENT)) {
        Token *token = advance(p);
        Node *right = parse_unary(p);
        if (right == NULL) {
            return NULL;
        }
        left = binary_node(token_binop(token->op), left, right, token->line);
        if (left == NULL) {
            return NULL;
        }
    }
    return left;
}

static Node *parse_add(Parser *p) {
    Node *left = parse_mul(p);
    if (left == NULL) {
        return NULL;
    }
    while (at_op(p, OP_PLUS) || at_op(p, OP_MINUS)) {
        Token *token = advance(p);
        Node *right = parse_mul(p);
        if (right == NULL) {
            return NULL;
        }
        left = binary_node(token_binop(token->op), left, right, token->line);
        if (left == NULL) {
            return NULL;
        }
    }
    return left;
}

static Node *parse_comparison(Parser *p) {
    Node *left = parse_add(p);
    if (left == NULL) {
        return NULL;
    }
    for (;;) {
        if (at_op(p, OP_EQ) || at_op(p, OP_NE) || at_op(p, OP_LT) ||
            at_op(p, OP_GT) || at_op(p, OP_LE) || at_op(p, OP_GE)) {
            Token *token = advance(p);
            Node *right = parse_add(p);
            if (right == NULL) {
                return NULL;
            }
            left = binary_node(token_binop(token->op), left, right, token->line);
            if (left == NULL) {
                return NULL;
            }
        } else if (at_kw(p, "在")) {
            Token *token = advance(p);
            Node *haystack = parse_add(p);
            Node *node;
            if (haystack == NULL) {
                return NULL;
            }
            if (at_kw(p, "里")) {
                advance(p);
            }
            node = node_new(N_IN, token->line);
            node->u.in.needle = left;
            node->u.in.haystack = haystack;
            left = node;
        } else {
            break;
        }
    }
    return left;
}

static Node *parse_not(Parser *p) {
    if (at_kw(p, "不") || at_op(p, OP_NOT)) {
        Token *token = advance(p);
        Node *operand = parse_not(p);
        Node *node;
        if (operand == NULL) {
            return NULL;
        }
        node = node_new(N_UNARY, token->line);
        node->u.unary.op = B_NOT;
        node->u.unary.operand = operand;
        return node;
    }
    return parse_comparison(p);
}

static Node *parse_and(Parser *p) {
    Node *left = parse_not(p);
    if (left == NULL) {
        return NULL;
    }
    while (at_kw(p, "并且")) {
        Token *token = advance(p);
        Node *right = parse_not(p);
        Node *node;
        if (right == NULL) {
            return NULL;
        }
        node = node_new(N_LOGICAL, token->line);
        node->u.logical.is_or = 0;
        node->u.logical.left = left;
        node->u.logical.right = right;
        left = node;
    }
    return left;
}

static Node *parse_or(Parser *p) {
    Node *left = parse_and(p);
    if (left == NULL) {
        return NULL;
    }
    while (at_kw(p, "或者")) {
        Token *token = advance(p);
        Node *right = parse_and(p);
        Node *node;
        if (right == NULL) {
            return NULL;
        }
        node = node_new(N_LOGICAL, token->line);
        node->u.logical.is_or = 1;
        node->u.logical.left = left;
        node->u.logical.right = right;
        left = node;
    }
    return left;
}

static Node *parse_expression(Parser *p) {
    return parse_or(p);
}

static Node *parse_statement(Parser *p) {
    Token *token = peek(p, 0);

    if (token->type == TK_MEOW) {
        Node *node;
        int line = token->line;
        if (!end_line(p)) {
            return NULL;
        }
        node = node_new(N_PASS, line);
        return node;
    }

    if (token->type != TK_IDENT) {
        fail(p, token->line, "这里应该写一句话喵");
        return NULL;
    }

    if (kstrcmp(token->text, "如果") == 0) {
        Node *node = node_new(N_IF, token->line);
        Branch *head = NULL;
        Branch **tail = &head;
        advance(p);
        for (;;) {
            Node *cond = parse_expression(p);
            Branch *branch;
            if (cond == NULL || !end_line(p)) {
                return NULL;
            }
            branch = (Branch *)kmalloc(sizeof(Branch));
            if (branch == NULL) {
                fail(p, token->line, "内存不够了喵");
                return NULL;
            }
            branch->cond = cond;
            branch->body = parse_suite(p);
            branch->next = NULL;
            if (branch->body == NULL) {
                return NULL;
            }
            *tail = branch;
            tail = &branch->next;
            if (at_kw(p, "不然如果")) {
                advance(p);
                continue;
            }
            if (at_kw(p, "不然") && peek(p, 1)->type == TK_IDENT &&
                kstrcmp(peek(p, 1)->text, "如果") == 0) {
                advance(p);
                advance(p);
                continue;
            }
            break;
        }
        node->u.ifs.branches = head;
        if (at_kw(p, "不然")) {
            advance(p);
            if (!end_line(p)) {
                return NULL;
            }
            node->u.ifs.else_body = parse_suite(p);
            if (node->u.ifs.else_body == NULL) {
                return NULL;
            }
        }
        return node;
    }

    if (kstrcmp(token->text, "只要") == 0) {
        Node *node = node_new(N_WHILE, token->line);
        advance(p);
        node->u.loop.cond = parse_expression(p);
        if (node->u.loop.cond == NULL || !end_line(p)) {
            return NULL;
        }
        node->u.loop.body = parse_suite(p);
        return node->u.loop.body == NULL ? NULL : node;
    }

    if (kstrcmp(token->text, "每个") == 0) {
        Node *node = node_new(N_FOREACH, token->line);
        advance(p);
        node->u.foreach.name = expect_name(p, "每个 后面的变量要起个名字喵");
        if (node->u.foreach.name == NULL) {
            return NULL;
        }
        if (!at_kw(p, "在")) {
            fail(p, peek(p, 0)->line, "每个 变量 后面要跟 在 喵");
            return NULL;
        }
        advance(p);
        node->u.foreach.iterable = parse_expression(p);
        if (node->u.foreach.iterable == NULL) {
            return NULL;
        }
        if (at_kw(p, "里")) {
            advance(p);
        }
        if (!end_line(p)) {
            return NULL;
        }
        node->u.foreach.body = parse_suite(p);
        return node->u.foreach.body == NULL ? NULL : node;
    }

    if (kstrcmp(token->text, "重复") == 0) {
        Node *node = node_new(N_REPEAT, token->line);
        advance(p);
        node->u.repeat.count = parse_expression(p);
        if (node->u.repeat.count == NULL) {
            return NULL;
        }
        if (!at_kw(p, "次")) {
            fail(p, peek(p, 0)->line, "重复 数字 后面要跟 次 喵");
            return NULL;
        }
        advance(p);
        if (!end_line(p)) {
            return NULL;
        }
        node->u.repeat.body = parse_suite(p);
        return node->u.repeat.body == NULL ? NULL : node;
    }

    if (kstrcmp(token->text, "喵法") == 0) {
        Node *node = node_new(N_FUNC, token->line);
        advance(p);
        node->u.func.name = expect_name(p, "喵法要起个名字喵");
        if (node->u.func.name == NULL) {
            return NULL;
        }
        if (!at_op(p, OP_LPAREN)) {
            fail(p, peek(p, 0)->line, "喵法名字后面要跟左括号喵");
            return NULL;
        }
        advance(p);
        if (!at_op(p, OP_RPAREN)) {
            for (;;) {
                char *param = expect_name(p, "参数要起个名字喵");
                if (param == NULL) {
                    return NULL;
                }
                if (node->u.func.param_count >= 8) {
                    fail(p, peek(p, 0)->line, "参数太多啦，猫爪数不过来了喵");
                    return NULL;
                }
                node->u.func.params[node->u.func.param_count++] = param;
                if (at_op(p, OP_ASSIGN)) {
                    fail(p, peek(p, 0)->line, "喵OS 1.0 的喵法还不支持默认参数喵");
                    return NULL;
                }
                if (at_op(p, OP_COMMA)) {
                    advance(p);
                    continue;
                }
                break;
            }
        }
        if (!at_op(p, OP_RPAREN)) {
            fail(p, peek(p, 0)->line, "喵法参数少了一个右括号喵");
            return NULL;
        }
        advance(p);
        if (!end_line(p)) {
            return NULL;
        }
        node->u.func.body = parse_suite(p);
        return node->u.func.body == NULL ? NULL : node;
    }

    if (kstrcmp(token->text, "回") == 0) {
        Node *node = node_new(N_RETURN, token->line);
        advance(p);
        if (!at_type(p, TK_MEOW)) {
            node->u.ret.value = parse_expression(p);
            if (node->u.ret.value == NULL) {
                return NULL;
            }
        }
        if (!end_line(p)) {
            return NULL;
        }
        return node;
    }

    if (kstrcmp(token->text, "停") == 0) {
        Node *node = node_new(N_BREAK, token->line);
        advance(p);
        return end_line(p) ? node : NULL;
    }
    if (kstrcmp(token->text, "继续") == 0) {
        Node *node = node_new(N_CONTINUE, token->line);
        advance(p);
        return end_line(p) ? node : NULL;
    }

    if (kstrcmp(token->text, "记住") == 0) {
        Node *node = node_new(N_LET, token->line);
        advance(p);
        node->u.let.name = expect_name(p, "记住 后面的变量要起个名字喵");
        if (node->u.let.name == NULL) {
            return NULL;
        }
        if (at_kw(p, "是") || at_op(p, OP_ASSIGN)) {
            advance(p);
        } else {
            fail(p, peek(p, 0)->line, "记住 变量 后面要跟 是 喵");
            return NULL;
        }
        node->u.let.value = parse_expression(p);
        if (node->u.let.value == NULL || !end_line(p)) {
            return NULL;
        }
        return node;
    }

    if (kstrcmp(token->text, "说") == 0) {
        Node *node = node_new(N_PRINT, token->line);
        NodeList *head = NULL;
        NodeList **tail = &head;
        advance(p);
        if (!at_type(p, TK_MEOW)) {
            for (;;) {
                Node *value = parse_expression(p);
                if (value == NULL) {
                    return NULL;
                }
                list_append(&head, &tail, value);
                if (at_op(p, OP_COMMA)) {
                    advance(p);
                    continue;
                }
                break;
            }
        }
        node->u.print.values = head;
        return end_line(p) ? node : NULL;
    }

    if (kstrcmp(token->text, "不然") == 0) {
        fail(p, token->line, "不然 只能跟在 如果 后面喵");
        return NULL;
    }

    {
        Node *expr = parse_expression(p);
        Node *node;
        if (expr == NULL) {
            return NULL;
        }
        if (at_kw(p, "变成") || at_op(p, OP_ASSIGN)) {
            Token *op = advance(p);
            Node *value = parse_expression(p);
            if (value == NULL) {
                return NULL;
            }
            if (expr->type != N_VAR && expr->type != N_INDEX) {
                fail(p, op->line, "只能给变量或者列表/字典的格子赋值喵");
                return NULL;
            }
            node = node_new(N_ASSIGN, op->line);
            node->u.assign.target = expr;
            node->u.assign.value = value;
            return end_line(p) ? node : NULL;
        }
        node = node_new(N_EXPR, expr->line);
        node->u.expr.expr = expr;
        return end_line(p) ? node : NULL;
    }
}

static NodeList *parse_program(Parser *p) {
    NodeList *head = NULL;
    NodeList **tail = &head;

    while (!at_type(p, TK_EOF)) {
        Node *statement;
        if (at_type(p, TK_NEWLINE)) {
            advance(p);
            continue;
        }
        statement = parse_statement(p);
        if (statement == NULL || has_error(p)) {
            return NULL;
        }
        list_append(&head, &tail, statement);
    }
    return head;
}

NodeList *parse_source(const char *source, char *error, u32 error_size,
                       int *error_line, int *need_more) {
    Token *tokens = NULL;
    int count = 0;
    int lex_line = 1;
    Parser p;
    NodeList *program;

    *need_more = 0;
    if (lex_source(source, &tokens, &count, error, error_size, &lex_line) != 0) {
        *error_line = lex_line;
        return NULL;
    }

    p.tokens = tokens;
    p.count = count;
    p.pos = 0;
    p.error[0] = '\0';
    p.error_line = 1;
    p.need_more = 0;

    program = parse_program(&p);
    if (program == NULL && !has_error(&p)) {
        Node *pass = node_new(N_PASS, 1);
        NodeList *item = (NodeList *)kmalloc(sizeof(NodeList));
        if (item != NULL) {
            item->node = pass;
            item->next = NULL;
            program = item;
        }
    }
    if (has_error(&p)) {
        kstrncpy(error, p.error, error_size - 1);
        error[error_size - 1] = '\0';
        *error_line = p.error_line;
        *need_more = p.need_more;
        return NULL;
    }
    *error_line = 0;
    return program;
}
