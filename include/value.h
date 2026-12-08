#ifndef MEOW_VALUE_H
#define MEOW_VALUE_H

#include "types.h"

typedef enum {
    VAL_NIL,
    VAL_BOOL,
    VAL_INT,
    VAL_STR,
    VAL_LIST,
    VAL_DICT
} ValueType;

typedef struct Str Str;
typedef struct List List;
typedef struct Dict Dict;

struct Str {
    int refs;
    u32 len;
    char data[];
};

typedef struct {
    ValueType type;
    union {
        int boolean;
        int integer;
        Str *str;
        List *list;
        Dict *dict;
    } as;
} Value;

typedef struct DictEntry {
    Value key;
    Value value;
} DictEntry;

struct List {
    int refs;
    int len;
    int cap;
    Value *items;
};

struct Dict {
    int refs;
    int len;
    int cap;
    DictEntry *entries;
};

typedef struct {
    char *data;
    u32 len;
    u32 cap;
} Buf;

void buf_init(Buf *b);
void buf_reserve(Buf *b, u32 need);
void buf_putc(Buf *b, char c);
void buf_puts(Buf *b, const char *s);
void buf_putn(Buf *b, const char *s, u32 n);
void buf_putint(Buf *b, int value);
char *buf_take(Buf *b);
void buf_free(Buf *b);

Value v_nil(void);
Value v_bool(int value);
Value v_int(int value);
Value v_str(const char *s);
Value v_str_take(char *s);
Value v_list(void);
Value v_dict(void);

Value v_ref(Value value);
void v_release(Value value);

int v_truthy(Value value);
int v_equal(Value a, Value b);
const char *v_type_name(Value value);
void v_render(Buf *out, Value value, int nested);
void v_print(Value value);
char *v_to_cstr(Value value);

Str *str_new(const char *s, u32 len);
Str *str_take(char *s);
Str *str_concat(Str *a, Str *b);
Str *str_substr(Str *src, u32 start, u32 len);
Str *str_from_int(int value);
Value v_substr(Str *src, u32 start, u32 len);
u32 str_char_len(Str *src);
Value v_char_at(Str *src, int index);
Str *str_reverse_chars(Str *src);

int list_len(Value value);
int list_get_value(Value value, int index, Value *out);
int list_set(Value value, int index, Value item);
int list_insert(Value value, int index, Value item);
int list_remove(Value value, int index, Value *out);
void list_push(Value value, Value item);
Value list_pop(Value value);

int dict_len(Value value);
int dict_get_value(Value value, Value key, Value *out);
int dict_has(Value value, Value key);
void dict_set(Value value, Value key, Value item);
int dict_remove(Value value, Value key, Value *out);

#endif
