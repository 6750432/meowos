#include "lexer.h"
#include "heap.h"
#include "kstring.h"

typedef struct {
    const char *src;
    int len;
    Token *tokens;
    int count;
    int cap;
    int indents[32];
    int indent_top;
    int bracket_depth;
    char *error;
    u32 error_size;
    int *error_line;
    int failed;
} Lexer;

typedef struct {
    const char *alias;
    const char *canonical;
} Alias;

static const Alias aliases[] = {
    {"let", "记住"}, {"var", "记住"},
    {"say", "说"}, {"print", "说"},
    {"if", "如果"}, {"elif", "不然如果"}, {"else", "不然"},
    {"while", "只要"},
    {"for", "每个"}, {"foreach", "每个"}, {"in", "在"},
    {"repeat", "重复"}, {"times", "次"},
    {"fn", "喵法"}, {"func", "喵法"}, {"function", "喵法"},
    {"return", "回"}, {"break", "停"}, {"continue", "继续"},
    {"true", "真"}, {"false", "假"},
    {"nil", "喵无"}, {"null", "喵无"},
    {"and", "并且"}, {"or", "或者"}, {"not", "不"},
    {"is", "是"},
    {"len", "长"}, {"int", "整"}, {"str", "字"}, {"type", "类型"},
    {"range", "范围"}, {"push", "推"}, {"pop", "弹"}, {"insert", "插"},
    {"remove", "删"}, {"delete", "删文件"}, {"rm", "删文件"}, {"sort", "排"}, {"reverse", "反"},
    {"join", "合"}, {"split", "切"}, {"contains", "含"},
    {"keys", "键"}, {"values", "值"}, {"sum", "和"},
    {"max", "最大"}, {"min", "最小"}, {"abs", "绝对值"},
    {"random", "随机"}, {"time", "时间"},
    {"read", "读文件"}, {"write", "写文件"}, {"files", "列文件"},
    {"input", "喵叫"}, {"clear", "清屏"},
    {NULL, NULL}
};

static int is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static int is_digit(char c) {
    return c >= '0' && c <= '9';
}

static int is_ascii_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_ident_byte(char c) {
    return is_ascii_alpha(c) || is_digit(c) || (u8)c >= 0x80;
}

static int match_at(const char *src, int pos, int end, const char *lit) {
    int i = 0;
    while (lit[i] != '\0') {
        if (pos + i >= end || src[pos + i] != lit[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static void set_error(Lexer *lx, int line, const char *message) {
    if (!lx->failed) {
        lx->failed = 1;
        *lx->error_line = line;
        kstrncpy(lx->error, message, lx->error_size - 1);
        lx->error[lx->error_size - 1] = '\0';
    }
}

static void emit(Lexer *lx, TokenType type, Op op, int line, int column) {
    Token *token;
    if (lx->count >= lx->cap) {
        int cap = lx->cap == 0 ? 256 : lx->cap * 2;
        lx->tokens = (Token *)krealloc(lx->tokens, (u32)cap * (u32)sizeof(Token));
        lx->cap = cap;
    }
    token = &lx->tokens[lx->count++];
    token->type = type;
    token->op = op;
    token->line = line;
    token->column = column;
    token->number = 0;
    token->text = NULL;
}

static void emit_ident(Lexer *lx, const char *text, int line, int column) {
    emit(lx, TK_IDENT, OP_NONE, line, column);
    lx->tokens[lx->count - 1].text = kstrdup(text);
}

static const char *canonical_alias(const char *word) {
    int i;
    for (i = 0; aliases[i].alias != NULL; i++) {
        if (kstrcmp(word, aliases[i].alias) == 0) {
            return aliases[i].canonical;
        }
    }
    return NULL;
}

static int is_comment_start(const char *src, int pos, int start, int end) {
    if (pos >= end) {
        return 0;
    }
    if (src[pos] == '#') {
        return 1;
    }
    if (match_at(src, pos, end, "悄悄话") &&
        (pos == start || is_space(src[pos - 1]))) {
        return 1;
    }
    return 0;
}

/* 返回去掉注释后的行尾位置喵。 */
static int strip_line_comment(const char *src, int start, int end) {
    int i = start;
    char quote = 0;
    while (i < end) {
        char c = src[i];
        if (quote != 0) {
            if (c == '\\' && i + 1 < end) {
                i += 2;
                continue;
            }
            if (c == quote) {
                quote = 0;
            }
            i++;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            i++;
            continue;
        }
        if (is_comment_start(src, i, start, end)) {
            return i;
        }
        i++;
    }
    return end;
}

static int is_meow_tail(const char *src, int pos, int end) {
    if (pos >= end) {
        return 0;
    }
    if (src[pos] == '!' || src[pos] == '~' || src[pos] == '.' || src[pos] == '?') {
        return 1;
    }
    if (match_at(src, pos, end, "！") || match_at(src, pos, end, "～") ||
        match_at(src, pos, end, "。") || match_at(src, pos, end, "？")) {
        return 1;
    }
    return 0;
}

static int meow_tail_len(const char *src, int pos, int end) {
    if (pos >= end) {
        return 0;
    }
    if (src[pos] == '!' || src[pos] == '~' || src[pos] == '.' || src[pos] == '?') {
        return 1;
    }
    if (match_at(src, pos, end, "！") || match_at(src, pos, end, "～") ||
        match_at(src, pos, end, "。") || match_at(src, pos, end, "？")) {
        return 3;
    }
    return 0;
}

static int scan_string(Lexer *lx, int *pos, int end, int line) {
    int start = *pos;
    char quote = lx->src[start];
    int i = start + 1;
    int content_start = i;
    char *text;

    while (i < end) {
        char c = lx->src[i];
        if (c == '\\' && i + 1 < end) {
            i += 2;
            continue;
        }
        if (c == quote) {
            text = (char *)kmalloc((u32)(i - content_start) + 1);
            if (text == NULL) {
                set_error(lx, line, "喵？内存不够了喵");
                return 0;
            }
            kmemcpy(text, lx->src + content_start, (u32)(i - content_start));
            text[i - content_start] = '\0';
            emit(lx, TK_STRING, OP_NONE, line, start + 1);
            lx->tokens[lx->count - 1].text = text;
            *pos = i + 1;
            return 1;
        }
        i++;
    }
    set_error(lx, line, "字符串没有关上喵");
    return 0;
}

static int fullwidth_op(const char *src, int pos, int end, Op *op, int *length) {
    if (match_at(src, pos, end, "，")) {
        *op = OP_COMMA;
        *length = 3;
        return 1;
    }
    if (match_at(src, pos, end, "：")) {
        *op = OP_COLON;
        *length = 3;
        return 1;
    }
    if (match_at(src, pos, end, "（")) {
        *op = OP_LPAREN;
        *length = 3;
        return 1;
    }
    if (match_at(src, pos, end, "）")) {
        *op = OP_RPAREN;
        *length = 3;
        return 1;
    }
    return 0;
}

static void update_bracket_depth(Lexer *lx, Op op) {
    if (op == OP_LPAREN || op == OP_LBRACKET || op == OP_LBRACE) {
        lx->bracket_depth++;
    } else if (op == OP_RPAREN || op == OP_RBRACKET || op == OP_RBRACE) {
        if (lx->bracket_depth > 0) {
            lx->bracket_depth--;
        }
    }
}

static void scan_tokens(Lexer *lx, int start, int end, int line) {
    int i = start;

    while (i < end && !lx->failed) {
        char c = lx->src[i];

        if (is_space(c)) {
            i++;
            continue;
        }

        if (match_at(lx->src, i, end, "喵")) {
            if (match_at(lx->src, i, end, "喵法")) {
                emit_ident(lx, "喵法", line, i + 1);
                i += 6;
                continue;
            }
            if (match_at(lx->src, i, end, "喵无")) {
                emit_ident(lx, "喵无", line, i + 1);
                i += 6;
                continue;
            }
            if (match_at(lx->src, i, end, "喵叫")) {
                emit_ident(lx, "喵叫", line, i + 1);
                i += 6;
                continue;
            }
            emit(lx, TK_MEOW, OP_NONE, line, i + 1);
            i += 3;
            while (match_at(lx->src, i, end, "喵")) {
                i += 3;
            }
            while (is_meow_tail(lx->src, i, end)) {
                i += meow_tail_len(lx->src, i, end);
            }
            continue;
        }

        {
            Op op;
            int oplen;
            if (fullwidth_op(lx->src, i, end, &op, &oplen)) {
                emit(lx, TK_OP, op, line, i + 1);
                update_bracket_depth(lx, op);
                i += oplen;
                continue;
            }
        }

        if (is_digit(c)) {
            int value = 0;
            int start_digits = i;
            while (i < end && is_digit(lx->src[i])) {
                value = value * 10 + (lx->src[i] - '0');
                i++;
            }
            if (i < end && lx->src[i] == '.') {
                set_error(lx, line, "喵OS 1.0 只吃整数喵，小数还在猫肚子里喵");
                return;
            }
            emit(lx, TK_NUMBER, OP_NONE, line, start_digits + 1);
            lx->tokens[lx->count - 1].number = value;
            continue;
        }

        if (c == '\'' || c == '"') {
            if (!scan_string(lx, &i, end, line)) {
                return;
            }
            continue;
        }

        if (is_ident_byte(c)) {
            int start_word = i;
            char word[64];
            int wlen = 0;
            const char *canonical;

            while (i < end && is_ident_byte(lx->src[i])) {
                if (match_at(lx->src, i, end, "喵")) {
                    break;
                }
                if (wlen < 63) {
                    word[wlen++] = lx->src[i];
                }
                i++;
            }
            word[wlen] = '\0';

            if (kstrcmp(word, "meow") == 0) {
                emit(lx, TK_MEOW, OP_NONE, line, start_word + 1);
                while (is_meow_tail(lx->src, i, end)) {
                    i += meow_tail_len(lx->src, i, end);
                }
                continue;
            }

            canonical = canonical_alias(word);
            emit_ident(lx, canonical == NULL ? word : canonical, line, start_word + 1);
            continue;
        }

        if (c == ';') {
            emit(lx, TK_MEOW, OP_NONE, line, i + 1);
            i++;
            continue;
        }

        if (i + 1 < end) {
            char pair[3] = {lx->src[i], lx->src[i + 1], '\0'};
            Op op = OP_NONE;
            if (kstrcmp(pair, "==") == 0) op = OP_EQ;
            else if (kstrcmp(pair, "!=") == 0) op = OP_NE;
            else if (kstrcmp(pair, ">=") == 0) op = OP_GE;
            else if (kstrcmp(pair, "<=") == 0) op = OP_LE;
            else if (kstrcmp(pair, "**") == 0) op = OP_POW;
            else if (kstrcmp(pair, "//") == 0) op = OP_SLASH2;
            if (kstrcmp(pair, "&&") == 0 || kstrcmp(pair, "||") == 0) {
                emit_ident(lx, kstrcmp(pair, "&&") == 0 ? "并且" : "或者",
                           line, i + 1);
                i += 2;
                continue;
            }
            if (op != OP_NONE) {
                emit(lx, TK_OP, op, line, i + 1);
                i += 2;
                continue;
            }
        }

        {
            Op op = OP_NONE;
            switch (c) {
                case '+': op = OP_PLUS; break;
                case '-': op = OP_MINUS; break;
                case '*': op = OP_STAR; break;
                case '/': op = OP_SLASH; break;
                case '%': op = OP_PERCENT; break;
                case '<': op = OP_LT; break;
                case '>': op = OP_GT; break;
                case '=': op = OP_ASSIGN; break;
                case '!': op = OP_NOT; break;
                case '(': op = OP_LPAREN; break;
                case ')': op = OP_RPAREN; break;
                case '[': op = OP_LBRACKET; break;
                case ']': op = OP_RBRACKET; break;
                case '{': op = OP_LBRACE; break;
                case '}': op = OP_RBRACE; break;
                case ',': op = OP_COMMA; break;
                case ':': op = OP_COLON; break;
                default: break;
            }
            if (op != OP_NONE) {
                emit(lx, TK_OP, op, line, i + 1);
                update_bracket_depth(lx, op);
                i++;
                continue;
            }
        }

        set_error(lx, line, "喵？我不认识这个符号喵");
        return;
    }
}

int lex_source(const char *source, Token **tokens, int *count,
               char *error, u32 error_size, int *error_line) {
    Lexer lx;
    int pos = 0;
    int line = 1;
    int len = (int)kstrlen(source);

    lx.src = source;
    lx.len = len;
    lx.tokens = NULL;
    lx.count = 0;
    lx.cap = 0;
    lx.indent_top = 1;
    lx.indents[0] = 0;
    lx.bracket_depth = 0;
    lx.error = error;
    lx.error_size = error_size;
    lx.error_line = error_line;
    lx.failed = 0;

    while (pos <= len) {
        int start = pos;
        int end = pos;
        int content_end;
        int first;
        int indent = 0;
        int continuing;

        while (end < len && source[end] != '\n') {
            end++;
        }

        content_end = strip_line_comment(source, start, end);
        continuing = lx.bracket_depth > 0;

        first = start;
        while (first < content_end && is_space(source[first])) {
            first++;
        }

        if (first < content_end) {
            if (!continuing) {
                int scan = start;
                while (scan < content_end && (source[scan] == ' ' || source[scan] == '\t')) {
                    indent += source[scan] == '\t' ? 4 : 1;
                    scan++;
                }
                if (lx.count == 0 && indent > 0) {
                    set_error(&lx, line, "文件开头不要缩进喵");
                    break;
                }
                if (indent > lx.indents[lx.indent_top - 1]) {
                    if (lx.indent_top >= 32) {
                        set_error(&lx, line, "缩进太深了喵");
                        break;
                    }
                    lx.indents[lx.indent_top++] = indent;
                    emit(&lx, TK_INDENT, OP_NONE, line, first + 1);
                } else if (indent < lx.indents[lx.indent_top - 1]) {
                    while (lx.indent_top > 1 && indent < lx.indents[lx.indent_top - 1]) {
                        lx.indent_top--;
                        emit(&lx, TK_DEDENT, OP_NONE, line, first + 1);
                    }
                    if (indent != lx.indents[lx.indent_top - 1]) {
                        set_error(&lx, line, "缩进对不齐喵");
                        break;
                    }
                }
            }

            scan_tokens(&lx, first, content_end, line);
            if (lx.failed) {
                break;
            }
            if (lx.bracket_depth == 0) {
                emit(&lx, TK_NEWLINE, OP_NONE, line, content_end + 1);
            }
        }

        if (end >= len) {
            break;
        }
        pos = end + 1;
        line++;
    }

    if (!lx.failed && lx.bracket_depth > 0) {
        set_error(&lx, line, "括号没有关上喵");
    }

    if (!lx.failed) {
        while (lx.indent_top > 1) {
            lx.indent_top--;
            emit(&lx, TK_DEDENT, OP_NONE, line, 1);
        }
        emit(&lx, TK_EOF, OP_NONE, line, 1);
    }

    *tokens = lx.tokens;
    *count = lx.count;
    return lx.failed ? -1 : 0;
}
