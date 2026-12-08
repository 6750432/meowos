#ifndef MEOW_AST_H
#define MEOW_AST_H

#include "types.h"

typedef enum {
    N_NUM,
    N_STR,
    N_BOOL,
    N_NIL,
    N_VAR,
    N_LIST,
    N_DICT,
    N_UNARY,
    N_BINARY,
    N_LOGICAL,
    N_CALL,
    N_INDEX,
    N_IN,
    N_LET,
    N_ASSIGN,
    N_PRINT,
    N_IF,
    N_WHILE,
    N_FOREACH,
    N_REPEAT,
    N_FUNC,
    N_RETURN,
    N_BREAK,
    N_CONTINUE,
    N_EXPR,
    N_PASS
} NodeType;

typedef enum {
    B_ADD = 0,
    B_SUB,
    B_MUL,
    B_DIV,
    B_IDIV,
    B_MOD,
    B_POW,
    B_EQ,
    B_NE,
    B_LT,
    B_GT,
    B_LE,
    B_GE,
    B_NOT
} BinOp;

typedef struct Node Node;

typedef struct NodeList {
    Node *node;
    struct NodeList *next;
} NodeList;

typedef struct Branch {
    Node *cond;
    NodeList *body;
    struct Branch *next;
} Branch;

typedef struct {
    Node *key;
    Node *value;
} DictPair;

struct Node {
    NodeType type;
    int line;
    union {
        int number;
        char *text;
        int boolean;
        struct {
            NodeList *items;
        } list;
        struct {
            DictPair *pairs;
            int count;
            int cap;
        } dict;
        struct {
            BinOp op;
            Node *operand;
        } unary;
        struct {
            BinOp op;
            Node *left;
            Node *right;
        } binary;
        struct {
            int is_or;
            Node *left;
            Node *right;
        } logical;
        struct {
            Node *callee;
            NodeList *args;
        } call;
        struct {
            Node *object;
            Node *index;
        } index;
        struct {
            Node *needle;
            Node *haystack;
        } in;
        struct {
            char *name;
            Node *value;
        } let;
        struct {
            Node *target;
            Node *value;
        } assign;
        struct {
            NodeList *values;
        } print;
        struct {
            Branch *branches;
            NodeList *else_body;
        } ifs;
        struct {
            Node *cond;
            NodeList *body;
        } loop;
        struct {
            char *name;
            Node *iterable;
            NodeList *body;
        } foreach;
        struct {
            Node *count;
            NodeList *body;
        } repeat;
        struct {
            char *name;
            char *params[8];
            int param_count;
            NodeList *body;
        } func;
        struct {
            Node *value;
        } ret;
        struct {
            Node *expr;
        } expr;
    } u;
};

#endif
