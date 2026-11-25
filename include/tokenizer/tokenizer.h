#ifndef TOKENIZER_H
#define TOKENIZER_H

#include "../common/common.h"

typedef enum {
    TK_IDENT,   /* identifiers */
    TK_KEYWORD, /* reserved words: int, if, return, ... */
    TK_NUM,     /* integer literals (decimal, octal, hex) */
    TK_CHAR,    /* character literals: 'a', '\n' (value in ival) */
    TK_STR,     /* string literals (decoded bytes in str/str_len) */
    TK_PUNCT,   /* operators and punctuation */
    TK_EOF
} TokenKind;

typedef struct {
    TokenKind kind;
    char *text;       /* spelling as written in the source */
    long long ival;   /* TK_NUM / TK_CHAR value */
    int is_long;      /* TK_NUM: literal has type long */
    char *str;        /* TK_STR: decoded bytes (NUL-terminated) */
    int str_len;      /* TK_STR: number of decoded bytes, excluding NUL */
    SrcLoc loc;
} Token;

typedef struct {
    Token *tokens;
    int count;
} TokenArray;

/* Reads and tokenizes a whole file. Returns NULL if the file cannot be read.
 * Lexical errors are reported through error_at(). */
TokenArray *tokenize_file(const char *path);

/* Tokenizes an in-memory buffer. */
TokenArray *tokenize_string(const char *filename, const char *src);

const char *token_kind_name(TokenKind kind);
void print_tokens(const TokenArray *toks);

#endif
