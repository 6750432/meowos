#ifndef MEOW_LEXER_H
#define MEOW_LEXER_H

#include "types.h"

typedef enum {
    TK_EOF,
    TK_NEWLINE,
    TK_INDENT,
    TK_DEDENT,
    TK_MEOW,
    TK_NUMBER,
    TK_STRING,
    TK_IDENT,
    TK_OP
} TokenType;

typedef enum {
    OP_NONE = 0,
    OP_PLUS,
    OP_MINUS,
    OP_STAR,
    OP_SLASH,
    OP_SLASH2,
    OP_PERCENT,
    OP_POW,
    OP_EQ,
    OP_NE,
    OP_LT,
    OP_GT,
    OP_LE,
    OP_GE,
    OP_ASSIGN,
    OP_NOT,
    OP_LPAREN,
    OP_RPAREN,
    OP_LBRACKET,
    OP_RBRACKET,
    OP_LBRACE,
    OP_RBRACE,
    OP_COMMA,
    OP_COLON
} Op;

typedef struct {
    TokenType type;
    Op op;
    int line;
    int column;
    int number;
    char *text;
} Token;

int lex_source(const char *source, Token **tokens, int *count,
               char *error, u32 error_size, int *error_line);

#endif
