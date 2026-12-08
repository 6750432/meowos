#include "value.h"
#include "console.h"
#include "heap.h"
#include "kstring.h"

/* ------------------------------------------------------------ Buf 喵 */

void buf_init(Buf *b) {
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

void buf_reserve(Buf *b, u32 need) {
    if (need <= b->cap) {
        return;
    }
    {
        u32 cap = b->cap == 0 ? 32u : b->cap;
        while (cap < need) {
            cap *= 2u;
        }
        b->data = (char *)krealloc(b->data, cap);
        b->cap = cap;
    }
}

void buf_putc(Buf *b, char c) {
    buf_reserve(b, b->len + 2);
    b->data[b->len++] = c;
    b->data[b->len] = '\0';
}

void buf_putn(Buf *b, const char *s, u32 n) {
    buf_reserve(b, b->len + n + 1);
    kmemcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

void buf_puts(Buf *b, const char *s) {
    buf_putn(b, s, kstrlen(s));
}

void buf_putint(Buf *b, int value) {
    char tmp[16];
    ksnprintf(tmp, sizeof(tmp), "%d", value);
    buf_puts(b, tmp);
}

char *buf_take(Buf *b) {
    char *data;
    if (b->data == NULL) {
        data = (char *)kmalloc(1);
        if (data != NULL) {
            data[0] = '\0';
        }
    } else {
        data = b->data;
    }
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
    return data;
}

void buf_free(Buf *b) {
    if (b->data != NULL) {
        kfree(b->data);
    }
    buf_init(b);
}

/* ------------------------------------------------------------ 字符串喵 */

Str *str_new(const char *s, u32 len) {
    Str *str = (Str *)kmalloc((u32)sizeof(Str) + len + 1);
    if (str == NULL) {
        return NULL;
    }
    str->refs = 1;
    str->len = len;
    if (len > 0 && s != NULL) {
        kmemcpy(str->data, s, len);
    }
    str->data[len] = '\0';
    return str;
}

Str *str_take(char *s) {
    u32 len = kstrlen(s);
    Str *str = (Str *)kmalloc((u32)sizeof(Str) + len + 1);
    if (str == NULL) {
        kfree(s);
        return NULL;
    }
    str->refs = 1;
    str->len = len;
    kmemcpy(str->data, s, len + 1);
    kfree(s);
    return str;
}

Str *str_concat(Str *a, Str *b) {
    Str *str = (Str *)kmalloc((u32)sizeof(Str) + a->len + b->len + 1);
    if (str == NULL) {
        return NULL;
    }
    str->refs = 1;
    str->len = a->len + b->len;
    kmemcpy(str->data, a->data, a->len);
    kmemcpy(str->data + a->len, b->data, b->len);
    str->data[str->len] = '\0';
    return str;
}

Str *str_substr(Str *src, u32 start, u32 len) {
    if (src == NULL) {
        return str_new("", 0);
    }
    if (start > src->len) {
        start = src->len;
    }
    if (start + len > src->len) {
        len = src->len - start;
    }
    return str_new(src->data + start, len);
}

Value v_substr(Str *src, u32 start, u32 len) {
    Value v;
    v.type = VAL_STR;
    v.as.str = str_substr(src, start, len);
    return v;
}

static u32 utf8_size_at(const char *s, u32 len, u32 pos) {
    u8 c;
    if (pos >= len) {
        return 0;
    }
    c = (u8)s[pos];
    if ((c & 0x80) == 0) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

u32 str_char_len(Str *src) {
    u32 count = 0;
    u32 pos = 0;
    if (src == NULL) {
        return 0;
    }
    while (pos < src->len) {
        u32 size = utf8_size_at(src->data, src->len, pos);
        if (size == 0 || pos + size > src->len) {
            size = 1;
        }
        pos += size;
        count++;
    }
    return count;
}

Value v_char_at(Str *src, int index) {
    u32 count;
    u32 wanted;
    u32 pos = 0;
    u32 seen = 0;
    if (src == NULL) {
        return v_nil();
    }
    count = str_char_len(src);
    if (index < 0) {
        index = (int)count + index;
    }
    if (index < 0 || (u32)index >= count) {
        return v_nil();
    }
    wanted = (u32)index;
    while (pos < src->len) {
        u32 size = utf8_size_at(src->data, src->len, pos);
        if (size == 0 || pos + size > src->len) {
            size = 1;
        }
        if (seen == wanted) {
            return v_substr(src, pos, size);
        }
        pos += size;
        seen++;
    }
    return v_nil();
}

Str *str_reverse_chars(Str *src) {
    u32 count;
    u32 pos;
    u32 out_pos = 0;
    char *tmp;
    if (src == NULL) {
        return str_new("", 0);
    }
    count = str_char_len(src);
    if (count == 0) {
        return str_new("", 0);
    }
    tmp = (char *)kmalloc(src->len + 1);
    if (tmp == NULL) {
        return NULL;
    }
    for (pos = count; pos > 0; pos--) {
        Value ch = v_char_at(src, (int)(pos - 1));
        if (ch.type == VAL_STR) {
            kmemcpy(tmp + out_pos, ch.as.str->data, ch.as.str->len);
            out_pos += ch.as.str->len;
            v_release(ch);
        }
    }
    tmp[out_pos] = '\0';
    return str_take(tmp);
}

Str *str_from_int(int value) {
    char tmp[16];
    ksnprintf(tmp, sizeof(tmp), "%d", value);
    return str_new(tmp, kstrlen(tmp));
}

/* ------------------------------------------------------------ 构造器喵 */

Value v_nil(void) {
    Value v;
    v.type = VAL_NIL;
    v.as.integer = 0;
    return v;
}

Value v_bool(int value) {
    Value v;
    v.type = VAL_BOOL;
    v.as.boolean = value ? 1 : 0;
    return v;
}

Value v_int(int value) {
    Value v;
    v.type = VAL_INT;
    v.as.integer = value;
    return v;
}

Value v_str(const char *s) {
    Value v;
    v.type = VAL_STR;
    v.as.str = str_new(s, kstrlen(s));
    return v;
}

Value v_str_take(char *s) {
    Value v;
    v.type = VAL_STR;
    v.as.str = str_take(s);
    return v;
}

Value v_list(void) {
    Value v;
    v.type = VAL_LIST;
    v.as.list = (List *)kmalloc(sizeof(List));
    if (v.as.list != NULL) {
        v.as.list->refs = 1;
        v.as.list->len = 0;
        v.as.list->cap = 0;
        v.as.list->items = NULL;
    }
    return v;
}

Value v_dict(void) {
    Value v;
    v.type = VAL_DICT;
    v.as.dict = (Dict *)kmalloc(sizeof(Dict));
    if (v.as.dict != NULL) {
        v.as.dict->refs = 1;
        v.as.dict->len = 0;
        v.as.dict->cap = 0;
        v.as.dict->entries = NULL;
    }
    return v;
}

/* ------------------------------------------------------------ 引用计数喵 */

Value v_ref(Value value) {
    if (value.type == VAL_STR && value.as.str != NULL) {
        value.as.str->refs++;
    } else if (value.type == VAL_LIST && value.as.list != NULL) {
        value.as.list->refs++;
    } else if (value.type == VAL_DICT && value.as.dict != NULL) {
        value.as.dict->refs++;
    }
    return value;
}

static void str_release(Str *str) {
    if (str == NULL) {
        return;
    }
    str->refs--;
    if (str->refs <= 0) {
        kfree(str);
    }
}

static void list_release(List *list) {
    int i;
    if (list == NULL) {
        return;
    }
    list->refs--;
    if (list->refs > 0) {
        return;
    }
    for (i = 0; i < list->len; i++) {
        v_release(list->items[i]);
    }
    if (list->items != NULL) {
        kfree(list->items);
    }
    kfree(list);
}

static void dict_release(Dict *dict) {
    int i;
    if (dict == NULL) {
        return;
    }
    dict->refs--;
    if (dict->refs > 0) {
        return;
    }
    for (i = 0; i < dict->len; i++) {
        v_release(dict->entries[i].key);
        v_release(dict->entries[i].value);
    }
    if (dict->entries != NULL) {
        kfree(dict->entries);
    }
    kfree(dict);
}

void v_release(Value value) {
    if (value.type == VAL_STR) {
        str_release(value.as.str);
    } else if (value.type == VAL_LIST) {
        list_release(value.as.list);
    } else if (value.type == VAL_DICT) {
        dict_release(value.as.dict);
    }
}

/* ------------------------------------------------------------ 真值/相等喵 */

int v_truthy(Value value) {
    switch (value.type) {
        case VAL_NIL:
            return 0;
        case VAL_BOOL:
            return value.as.boolean != 0;
        case VAL_INT:
            return value.as.integer != 0;
        case VAL_STR:
            return value.as.str != NULL && value.as.str->len > 0;
        case VAL_LIST:
            return value.as.list != NULL && value.as.list->len > 0;
        case VAL_DICT:
            return value.as.dict != NULL && value.as.dict->len > 0;
    }
    return 0;
}

static int equal_depth(Value a, Value b, int depth) {
    int i;
    if (depth > 8) {
        return 0;
    }
    if (a.type != b.type) {
        return 0;
    }
    switch (a.type) {
        case VAL_NIL:
            return 1;
        case VAL_BOOL:
            return a.as.boolean == b.as.boolean;
        case VAL_INT:
            return a.as.integer == b.as.integer;
        case VAL_STR:
            if (a.as.str == NULL || b.as.str == NULL) {
                return a.as.str == b.as.str;
            }
            return a.as.str->len == b.as.str->len &&
                   kstrncmp(a.as.str->data, b.as.str->data, a.as.str->len) == 0;
        case VAL_LIST:
            if (a.as.list == NULL || b.as.list == NULL) {
                return a.as.list == b.as.list;
            }
            if (a.as.list->len != b.as.list->len) {
                return 0;
            }
            for (i = 0; i < a.as.list->len; i++) {
                if (!equal_depth(a.as.list->items[i], b.as.list->items[i], depth + 1)) {
                    return 0;
                }
            }
            return 1;
        case VAL_DICT:
            if (a.as.dict == NULL || b.as.dict == NULL) {
                return a.as.dict == b.as.dict;
            }
            if (a.as.dict->len != b.as.dict->len) {
                return 0;
            }
            for (i = 0; i < a.as.dict->len; i++) {
                Value other;
                if (!dict_get_value(b, a.as.dict->entries[i].key, &other)) {
                    return 0;
                }
                if (!equal_depth(a.as.dict->entries[i].value, other, depth + 1)) {
                    return 0;
                }
            }
            return 1;
    }
    return 0;
}

int v_equal(Value a, Value b) {
    return equal_depth(a, b, 0);
}

const char *v_type_name(Value value) {
    switch (value.type) {
        case VAL_NIL:
            return "喵无";
        case VAL_BOOL:
            return "真假";
        case VAL_INT:
            return "数字";
        case VAL_STR:
            return "字";
        case VAL_LIST:
            return "列表";
        case VAL_DICT:
            return "字典";
    }
    return "神秘东西";
}

/* ------------------------------------------------------------ 显示喵 */

static void render_depth(Buf *out, Value value, int nested, int depth) {
    int i;
    if (depth > 8) {
        buf_puts(out, "...");
        return;
    }
    switch (value.type) {
        case VAL_NIL:
            buf_puts(out, "喵无");
            break;
        case VAL_BOOL:
            buf_puts(out, value.as.boolean ? "真" : "假");
            break;
        case VAL_INT:
            buf_putint(out, value.as.integer);
            break;
        case VAL_STR:
            if (value.as.str == NULL) {
                buf_puts(out, nested ? "\"\"" : "");
                break;
            }
            if (nested) {
                buf_putc(out, '"');
                for (i = 0; i < (int)value.as.str->len; i++) {
                    char c = value.as.str->data[i];
                    if (c == '"' || c == '\\') {
                        buf_putc(out, '\\');
                    }
                    buf_putc(out, c);
                }
                buf_putc(out, '"');
            } else {
                buf_putn(out, value.as.str->data, value.as.str->len);
            }
            break;
        case VAL_LIST:
            buf_putc(out, '[');
            for (i = 0; i < value.as.list->len; i++) {
                if (i > 0) {
                    buf_puts(out, ", ");
                }
                render_depth(out, value.as.list->items[i], 1, depth + 1);
            }
            buf_putc(out, ']');
            break;
        case VAL_DICT:
            buf_putc(out, '{');
            for (i = 0; i < value.as.dict->len; i++) {
                if (i > 0) {
                    buf_puts(out, ", ");
                }
                render_depth(out, value.as.dict->entries[i].key, 1, depth + 1);
                buf_puts(out, ": ");
                render_depth(out, value.as.dict->entries[i].value, 1, depth + 1);
            }
            buf_putc(out, '}');
            break;
    }
}

void v_render(Buf *out, Value value, int nested) {
    render_depth(out, value, nested, 0);
}

void v_print(Value value) {
    Buf b;
    buf_init(&b);
    v_render(&b, value, 0);
    console_write(b.data == NULL ? "" : b.data);
    buf_free(&b);
}

char *v_to_cstr(Value value) {
    Buf b;
    buf_init(&b);
    v_render(&b, value, 0);
    return buf_take(&b);
}

/* ------------------------------------------------------------ 列表喵 */

int list_len(Value value) {
    return value.type == VAL_LIST && value.as.list != NULL ? value.as.list->len : 0;
}

int list_get_value(Value value, int index, Value *out) {
    List *list;
    int real;
    if (value.type != VAL_LIST || value.as.list == NULL) {
        return 0;
    }
    list = value.as.list;
    real = index >= 0 ? index : list->len + index;
    if (real < 0 || real >= list->len) {
        return 0;
    }
    *out = list->items[real];
    return 1;
}

int list_set(Value value, int index, Value item) {
    List *list;
    int real;
    if (value.type != VAL_LIST || value.as.list == NULL) {
        return 0;
    }
    list = value.as.list;
    real = index >= 0 ? index : list->len + index;
    if (real < 0 || real >= list->len) {
        return 0;
    }
    {
        Value fresh = v_ref(item);
        v_release(list->items[real]);
        list->items[real] = fresh;
    }
    return 1;
}

int list_insert(Value value, int index, Value item) {
    List *list;
    int real;
    int i;
    if (value.type != VAL_LIST || value.as.list == NULL) {
        return 0;
    }
    list = value.as.list;
    real = index >= 0 ? index : list->len + index + 1;
    if (real < 0 || real > list->len) {
        return 0;
    }
    if (list->len >= list->cap) {
        int cap = list->cap == 0 ? 8 : list->cap * 2;
        list->items = (Value *)krealloc(list->items, (u32)cap * (u32)sizeof(Value));
        list->cap = cap;
    }
    for (i = list->len; i > real; i--) {
        list->items[i] = list->items[i - 1];
    }
    list->items[real] = v_ref(item);
    list->len++;
    return 1;
}

int list_remove(Value value, int index, Value *out) {
    List *list;
    int real;
    int i;
    if (value.type != VAL_LIST || value.as.list == NULL) {
        return 0;
    }
    list = value.as.list;
    real = index >= 0 ? index : list->len + index;
    if (real < 0 || real >= list->len) {
        return 0;
    }
    *out = list->items[real];
    for (i = real; i + 1 < list->len; i++) {
        list->items[i] = list->items[i + 1];
    }
    list->len--;
    return 1;
}

void list_push(Value value, Value item) {
    List *list;
    if (value.type != VAL_LIST || value.as.list == NULL) {
        return;
    }
    list = value.as.list;
    if (list->len >= list->cap) {
        int cap = list->cap == 0 ? 8 : list->cap * 2;
        list->items = (Value *)krealloc(list->items, (u32)cap * (u32)sizeof(Value));
        list->cap = cap;
    }
    list->items[list->len++] = v_ref(item);
}

Value list_pop(Value value) {
    List *list;
    if (value.type != VAL_LIST || value.as.list == NULL || value.as.list->len == 0) {
        return v_nil();
    }
    list = value.as.list;
    return list->items[--list->len];
}

/* ------------------------------------------------------------ 字典喵 */

int dict_len(Value value) {
    return value.type == VAL_DICT && value.as.dict != NULL ? value.as.dict->len : 0;
}

int dict_get_value(Value value, Value key, Value *out) {
    Dict *dict;
    int i;
    if (value.type != VAL_DICT || value.as.dict == NULL) {
        return 0;
    }
    dict = value.as.dict;
    for (i = 0; i < dict->len; i++) {
        if (v_equal(dict->entries[i].key, key)) {
            *out = dict->entries[i].value;
            return 1;
        }
    }
    return 0;
}

int dict_has(Value value, Value key) {
    Value ignored;
    return dict_get_value(value, key, &ignored);
}

int dict_remove(Value value, Value key, Value *out) {
    Dict *dict;
    int i;
    int j;
    if (value.type != VAL_DICT || value.as.dict == NULL) {
        return 0;
    }
    dict = value.as.dict;
    for (i = 0; i < dict->len; i++) {
        if (v_equal(dict->entries[i].key, key)) {
            v_release(dict->entries[i].key);
            *out = dict->entries[i].value;
            for (j = i; j + 1 < dict->len; j++) {
                dict->entries[j] = dict->entries[j + 1];
            }
            dict->len--;
            return 1;
        }
    }
    return 0;
}

void dict_set(Value value, Value key, Value item) {
    Dict *dict;
    int i;
    if (value.type != VAL_DICT || value.as.dict == NULL) {
        return;
    }
    dict = value.as.dict;
    for (i = 0; i < dict->len; i++) {
        if (v_equal(dict->entries[i].key, key)) {
            Value fresh = v_ref(item);
            v_release(dict->entries[i].value);
            dict->entries[i].value = fresh;
            return;
        }
    }
    if (dict->len >= dict->cap) {
        int cap = dict->cap == 0 ? 8 : dict->cap * 2;
        dict->entries = (DictEntry *)krealloc(
            dict->entries, (u32)cap * (u32)sizeof(DictEntry));
        dict->cap = cap;
    }
    dict->entries[dict->len].key = v_ref(key);
    dict->entries[dict->len].value = v_ref(item);
    dict->len++;
}
