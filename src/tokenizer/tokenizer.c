/*
 * Tokenizer: turns a whole source file into an array of tokens, each with a
 * line and column. It also implements the tiny preprocessor the compiler
 * supports:
 *
 *   #include <stdio.h>  (and a few other libc headers) injects built-in
 *                       prototypes for the common libc functions;
 *   #define NAME tokens  object-like macros, expanded when NAME is lexed;
 *   #undef NAME
 */
#include "../../include/tokenizer/tokenizer.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Built-in headers                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *name;
    const char *text;
} BuiltinHeader;

/* size_t is spelled 'long': same size and calling convention on LP64. */
static const BuiltinHeader builtin_headers[] = {
    {"stdio.h",
     "int printf(const char *fmt, ...);\n"
     "int sprintf(char *buf, const char *fmt, ...);\n"
     "int snprintf(char *buf, long n, const char *fmt, ...);\n"
     "int putchar(int c);\n"
     "int puts(const char *s);\n"
     "int getchar(void);\n"
     "#define EOF (-1)\n"
     "#define NULL ((void *)0)\n"},
    {"stdlib.h",
     "void *malloc(long size);\n"
     "void *calloc(long n, long size);\n"
     "void *realloc(void *p, long size);\n"
     "void free(void *p);\n"
     "void exit(int status);\n"
     "void abort(void);\n"
     "int abs(int x);\n"
     "int atoi(const char *s);\n"
     "long atol(const char *s);\n"
     "int rand(void);\n"
     "void srand(int seed);\n"
     "#define NULL ((void *)0)\n"
     "#define EXIT_SUCCESS 0\n"
     "#define EXIT_FAILURE 1\n"},
    {"string.h",
     "long strlen(const char *s);\n"
     "int strcmp(const char *a, const char *b);\n"
     "int strncmp(const char *a, const char *b, long n);\n"
     "char *strcpy(char *dst, const char *src);\n"
     "char *strncpy(char *dst, const char *src, long n);\n"
     "char *strcat(char *dst, const char *src);\n"
     "char *strchr(const char *s, int c);\n"
     "void *memset(void *p, int c, long n);\n"
     "void *memcpy(void *dst, const void *src, long n);\n"
     "int memcmp(const void *a, const void *b, long n);\n"
     "#define NULL ((void *)0)\n"},
    {"ctype.h",
     "int isdigit(int c);\n"
     "int isalpha(int c);\n"
     "int isalnum(int c);\n"
     "int isspace(int c);\n"
     "int isupper(int c);\n"
     "int islower(int c);\n"
     "int toupper(int c);\n"
     "int tolower(int c);\n"},
    {"stddef.h", "#define NULL ((void *)0)\n"},
};

/* ------------------------------------------------------------------ */
/* Lexer state                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    Token *toks;
    int ntoks;
} Macro;

typedef struct {
    /* output */
    Token *out;
    int count;
    int cap;
    /* macros */
    Macro *macros;
    int nmacros;
    int macro_cap;
} Lexer;

typedef struct {
    const char *file;
    const char *src;
    const char *p;
    const char *line_start;
    int line;
    const SrcLoc *override; /* all tokens get this location (header text) */
} Cursor;

static const char *keywords[] = {
    "void",   "char",     "int",    "long",     "short",   "signed",  "unsigned", "const",
    "static", "extern",   "if",     "else",     "while",   "do",      "for",      "return",
    "break",  "continue", "sizeof", "struct",   "union",   "enum",    "typedef",  "switch",
    "case",   "default",  "goto",   "float",    "double",  "volatile", "register", "auto",
    "inline", "_Bool",    "restrict",
};

static const char *puncts[] = {
    "<<=", ">>=", "...", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||",
    "+=",  "-=",  "*=",  "/=", "%=", "&=", "|=", "^=",
};

static SrcLoc loc_of(Cursor *c, const char *at) {
    if (c->override) return *c->override;
    SrcLoc loc = {c->file, c->line, (int)(at - c->line_start) + 1};
    return loc;
}

static Token *push_token(Lexer *L, TokenKind kind, const char *start, const char *end, SrcLoc loc) {
    if (L->count == L->cap) {
        int cap = L->cap ? L->cap * 2 : 1024;
        Token *t = xalloc(sizeof(Token) * (size_t)cap);
        if (L->count) memcpy(t, L->out, sizeof(Token) * (size_t)L->count);
        L->out = t;
        L->cap = cap;
    }
    Token *t = &L->out[L->count++];
    memset(t, 0, sizeof(*t));
    t->kind = kind;
    t->text = xstrndup(start, (size_t)(end - start));
    t->loc = loc;
    return t;
}

static Macro *find_macro(Lexer *L, const char *name) {
    for (int i = 0; i < L->nmacros; i++)
        if (L->macros[i].name && strcmp(L->macros[i].name, name) == 0) return &L->macros[i];
    return NULL;
}

static void define_macro(Lexer *L, char *name, Token *toks, int ntoks) {
    Macro *m = find_macro(L, name);
    if (!m) {
        if (L->nmacros == L->macro_cap) {
            int cap = L->macro_cap ? L->macro_cap * 2 : 16;
            Macro *ms = xalloc(sizeof(Macro) * (size_t)cap);
            if (L->nmacros) memcpy(ms, L->macros, sizeof(Macro) * (size_t)L->nmacros);
            L->macros = ms;
            L->macro_cap = cap;
        }
        m = &L->macros[L->nmacros++];
    }
    m->name = name;
    m->toks = toks;
    m->ntoks = ntoks;
}

/* Pushes the expansion of m, rescanning it for further macros. 'active'
 * lists the macros being expanded, which are not expanded again. */
typedef struct Active {
    const Macro *m;
    const struct Active *next;
} Active;

static void expand_macro(Lexer *L, const Macro *m, SrcLoc loc, const Active *active) {
    Active self = {m, active};
    for (int i = 0; i < m->ntoks; i++) {
        const Token *src = &m->toks[i];
        if (src->kind == TK_IDENT) {
            const Macro *inner = find_macro(L, src->text);
            int busy = 0;
            for (const Active *a = &self; a; a = a->next)
                if (inner == a->m) busy = 1;
            if (inner && !busy) {
                expand_macro(L, inner, loc, &self);
                continue;
            }
        }
        Token *t = push_token(L, TK_EOF, "", "", loc);
        *t = *src;
        t->loc = loc;
    }
}

static int is_ident_start(int c) { return isalpha(c) || c == '_'; }
static int is_ident_char(int c) { return isalnum(c) || c == '_'; }

/* ------------------------------------------------------------------ */
/* Literals                                                            */
/* ------------------------------------------------------------------ */

/* Decodes one (possibly escaped) character at *pp, advancing it. */
static int read_char(Cursor *c, const char **pp) {
    const char *p = *pp;
    if (*p != '\\') {
        *pp = p + 1;
        return (unsigned char)*p;
    }
    const char *esc = p;
    p++;
    int v;
    switch (*p) {
    case 'n': v = '\n'; p++; break;
    case 't': v = '\t'; p++; break;
    case 'r': v = '\r'; p++; break;
    case 'a': v = '\a'; p++; break;
    case 'b': v = '\b'; p++; break;
    case 'f': v = '\f'; p++; break;
    case 'v': v = '\v'; p++; break;
    case 'e': v = 27; p++; break;
    case '\\': v = '\\'; p++; break;
    case '\'': v = '\''; p++; break;
    case '"': v = '"'; p++; break;
    case '?': v = '?'; p++; break;
    case 'x':
        p++;
        if (!isxdigit((unsigned char)*p)) {
            error_at(loc_of(c, esc), "\\x used with no following hex digits");
            v = 0;
            break;
        }
        v = 0;
        while (isxdigit((unsigned char)*p)) {
            int d = isdigit((unsigned char)*p) ? *p - '0' : (tolower((unsigned char)*p) - 'a' + 10);
            v = (v * 16 + d) & 0xff;
            p++;
        }
        break;
    default:
        if (*p >= '0' && *p <= '7') {
            v = 0;
            for (int i = 0; i < 3 && *p >= '0' && *p <= '7'; i++) v = v * 8 + (*p++ - '0');
            v &= 0xff;
        } else {
            error_at(loc_of(c, esc), "unknown escape sequence '\\%c'", *p ? *p : ' ');
            v = *p ? (unsigned char)*p++ : 0;
        }
    }
    *pp = p;
    return v;
}

static void lex_number(Lexer *L, Cursor *c) {
    const char *start = c->p;
    const char *p = start;
    int base = 10;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        base = 16;
        p += 2;
    } else if (p[0] == '0') {
        base = 8;
    }
    unsigned long long v = 0;
    int overflow = 0, ndigits = 0, bad_digit = 0;
    for (;; p++) {
        int ch = (unsigned char)*p, d;
        if (isdigit(ch)) d = ch - '0';
        else if (base == 16 && isxdigit(ch)) d = tolower(ch) - 'a' + 10;
        else break;
        if (d >= base) bad_digit = 1;
        if (v > (ULLONG_MAX - (unsigned)d) / (unsigned)base) overflow = 1;
        v = v * (unsigned)base + (unsigned)d;
        ndigits++;
    }
    SrcLoc loc = loc_of(c, start);
    int is_long = 0, is_unsigned = 0;
    while (*p == 'l' || *p == 'L' || *p == 'u' || *p == 'U') {
        if (*p == 'u' || *p == 'U') is_unsigned = 1;
        else is_long = 1;
        p++;
    }
    if (*p == '.' || ((*p == 'e' || *p == 'E') && base == 10)) {
        error_at(loc, "floating-point literals are not supported");
        while (is_ident_char((unsigned char)*p) || *p == '.') p++;
    } else if (is_ident_char((unsigned char)*p)) {
        const char *s = p;
        while (is_ident_char((unsigned char)*p)) p++;
        error_at(loc, "invalid suffix '%.*s' on integer constant", (int)(p - s), s);
    } else if (base == 16 && ndigits == 0) {
        error_at(loc, "invalid hexadecimal constant");
    } else if (bad_digit) {
        error_at(loc, "invalid digit in octal constant");
    } else if (is_unsigned) {
        error_at(loc, "unsigned integer constants are not supported");
    } else if (overflow || v > (unsigned long long)LLONG_MAX) {
        error_at(loc, "integer constant is too large");
    }
    Token *t = push_token(L, TK_NUM, start, p, loc);
    t->ival = (long long)(v & (unsigned long long)LLONG_MAX);
    t->is_long = is_long || v > (unsigned long long)INT_MAX;
    c->p = p;
}

static void lex_char(Lexer *L, Cursor *c) {
    const char *start = c->p;
    SrcLoc loc = loc_of(c, start);
    const char *p = start + 1;
    if (*p == '\'' ) {
        error_at(loc, "empty character constant");
        c->p = p + 1;
        return;
    }
    if (*p == '\n' || *p == '\0') {
        error_at(loc, "unterminated character constant");
        c->p = p;
        return;
    }
    int v = read_char(c, &p);
    if (*p != '\'') {
        while (*p && *p != '\'' && *p != '\n') p++;
        if (*p == '\'') {
            error_at(loc, "multi-character constants are not supported");
            p++;
        } else {
            error_at(loc, "unterminated character constant");
        }
        c->p = p;
        return;
    }
    p++;
    Token *t = push_token(L, TK_CHAR, start, p, loc);
    t->ival = (signed char)v; /* char is signed */
    c->p = p;
}

static void lex_string(Lexer *L, Cursor *c) {
    const char *start = c->p;
    SrcLoc loc = loc_of(c, start);
    const char *p = start + 1;
    StrBuf buf;
    sb_init(&buf);
    while (*p != '"') {
        if (*p == '\n' || *p == '\0') {
            error_at(loc, "unterminated string literal");
            sb_free(&buf);
            c->p = p;
            return;
        }
        sb_putc(&buf, (char)read_char(c, &p));
    }
    p++;
    Token *t = push_token(L, TK_STR, start, p, loc);
    t->str = xalloc(buf.len + 1);
    memcpy(t->str, buf.data, buf.len);
    t->str_len = (int)buf.len;
    sb_free(&buf);
    c->p = p;
}

/* ------------------------------------------------------------------ */
/* Main loop                                                           */
/* ------------------------------------------------------------------ */

static void lex(Lexer *L, Cursor *c);

static void skip_to_eol(Cursor *c) {
    while (*c->p && *c->p != '\n') c->p++;
}

static void skip_hspace(Cursor *c) {
    while (*c->p == ' ' || *c->p == '\t' || *c->p == '\r' || *c->p == '\f' || *c->p == '\v') c->p++;
}

static char *read_ident(Cursor *c) {
    if (!is_ident_start((unsigned char)*c->p)) return NULL;
    const char *s = c->p;
    while (is_ident_char((unsigned char)*c->p)) c->p++;
    return xstrndup(s, (size_t)(c->p - s));
}

/* Handles a directive; c->p points just past '#'. Returns the name of a
 * macro whose body starts here (for #define), or NULL. */
static char *directive(Lexer *L, Cursor *c, const char *hash) {
    SrcLoc loc = loc_of(c, hash);
    skip_hspace(c);
    if (*c->p == '\n' || *c->p == '\0') return NULL; /* null directive */
    const char *name_at = c->p;
    char *name = read_ident(c);
    if (!name) {
        error_at(loc, "invalid preprocessing directive");
        skip_to_eol(c);
        return NULL;
    }
    if (strcmp(name, "include") == 0) {
        skip_hspace(c);
        char close = *c->p == '<' ? '>' : *c->p == '"' ? '"' : 0;
        if (!close) {
            error_at(loc, "expected \"FILENAME\" or <FILENAME> after #include");
            skip_to_eol(c);
            return NULL;
        }
        const char *s = ++c->p;
        while (*c->p && *c->p != close && *c->p != '\n') c->p++;
        char *hdr = xstrndup(s, (size_t)(c->p - s));
        if (*c->p == close) c->p++;
        skip_to_eol(c);
        for (size_t i = 0; i < sizeof(builtin_headers) / sizeof(builtin_headers[0]); i++) {
            if (strcmp(builtin_headers[i].name, hdr) == 0) {
                Cursor sub = {"<builtin>", builtin_headers[i].text, builtin_headers[i].text,
                              builtin_headers[i].text, 1, NULL};
                SrcLoc *ov = xalloc(sizeof(SrcLoc));
                *ov = loc;
                sub.override = ov;
                lex(L, &sub);
                return NULL;
            }
        }
        error_at(loc, "unsupported header '%s' (built-in: stdio.h, stdlib.h, string.h, ctype.h, stddef.h)",
                 hdr);
        return NULL;
    }
    if (strcmp(name, "define") == 0) {
        skip_hspace(c);
        char *mname = read_ident(c);
        if (!mname) {
            error_at(loc, "macro name must be an identifier");
            skip_to_eol(c);
            return NULL;
        }
        if (*c->p == '(') {
            error_at(loc, "function-like macros are not supported");
            skip_to_eol(c);
            return NULL;
        }
        return mname;
    }
    if (strcmp(name, "undef") == 0) {
        skip_hspace(c);
        char *mname = read_ident(c);
        Macro *m = mname ? find_macro(L, mname) : NULL;
        if (m) m->name = NULL;
        skip_to_eol(c);
        return NULL;
    }
    if (strcmp(name, "pragma") == 0) {
        skip_to_eol(c);
        return NULL;
    }
    error_at(loc_of(c, name_at), "unsupported preprocessing directive '#%s'", name);
    skip_to_eol(c);
    return NULL;
}

static int is_keyword(const char *s) {
    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
        if (strcmp(keywords[i], s) == 0) return 1;
    return 0;
}

static void lex(Lexer *L, Cursor *c) {
    int at_bol = 1;
    char *defining = NULL; /* macro currently being defined */
    int def_start = 0;

    for (;;) {
        char ch = *c->p;
        if (ch == '\n' || ch == '\0') {
            if (defining) {
                int n = L->count - def_start;
                Token *body = xalloc(sizeof(Token) * (size_t)(n ? n : 1));
                if (n) memcpy(body, L->out + def_start, sizeof(Token) * (size_t)n);
                define_macro(L, defining, body, n);
                L->count = def_start;
                defining = NULL;
            }
            if (ch == '\0') break;
            c->p++;
            c->line++;
            c->line_start = c->p;
            at_bol = 1;
            continue;
        }
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\f' || ch == '\v') {
            c->p++;
            continue;
        }
        if (ch == '\\' && c->p[1] == '\n') { /* line splice */
            c->p += 2;
            c->line++;
            c->line_start = c->p;
            continue;
        }
        if (ch == '/' && c->p[1] == '/') {
            skip_to_eol(c);
            continue;
        }
        if (ch == '/' && c->p[1] == '*') {
            const char *start = c->p;
            SrcLoc loc = loc_of(c, start);
            c->p += 2;
            while (*c->p && !(c->p[0] == '*' && c->p[1] == '/')) {
                if (*c->p == '\n') {
                    c->line++;
                    c->line_start = c->p + 1;
                }
                c->p++;
            }
            if (!*c->p) {
                error_at(loc, "unterminated comment");
                break;
            }
            c->p += 2;
            continue;
        }
        if (ch == '#' && at_bol && !defining) {
            const char *hash = c->p++;
            char *name = directive(L, c, hash);
            if (name) {
                defining = name;
                def_start = L->count;
            }
            continue;
        }
        at_bol = 0;

        const char *start = c->p;
        SrcLoc loc = loc_of(c, start);
        unsigned char uc = (unsigned char)ch;

        if (is_ident_start(uc)) {
            while (is_ident_char((unsigned char)*c->p)) c->p++;
            char *word = xstrndup(start, (size_t)(c->p - start));
            Macro *m = defining ? NULL : find_macro(L, word); /* bodies expand lazily */
            if (m) {
                expand_macro(L, m, loc, NULL);
                continue;
            }
            push_token(L, is_keyword(word) ? TK_KEYWORD : TK_IDENT, start, c->p, loc);
            continue;
        }
        if (isdigit(uc)) {
            lex_number(L, c);
            continue;
        }
        if (ch == '\'') {
            lex_char(L, c);
            continue;
        }
        if (ch == '"') {
            lex_string(L, c);
            continue;
        }
        int matched = 0;
        for (size_t i = 0; i < sizeof(puncts) / sizeof(puncts[0]); i++) {
            size_t n = strlen(puncts[i]);
            if (strncmp(c->p, puncts[i], n) == 0) {
                c->p += n;
                push_token(L, TK_PUNCT, start, c->p, loc);
                matched = 1;
                break;
            }
        }
        if (matched) continue;
        if (strchr("+-*/%<>=!&|^~?:;,.(){}[]", ch)) {
            c->p++;
            push_token(L, TK_PUNCT, start, c->p, loc);
            continue;
        }
        if (uc >= 32 && uc < 127) error_at(loc, "unexpected character '%c'", ch);
        else error_at(loc, "unexpected byte 0x%02x in source", uc);
        c->p++;
    }
}

TokenArray *tokenize_string(const char *filename, const char *src) {
    Lexer L;
    memset(&L, 0, sizeof(L));
    Cursor c = {filename, src, src, src, 1, NULL};
    lex(&L, &c);
    SrcLoc eof = {filename, c.line, (int)(c.p - c.line_start) + 1};
    push_token(&L, TK_EOF, "", "", eof);
    TokenArray *arr = xalloc(sizeof(TokenArray));
    arr->tokens = L.out;
    arr->count = L.count;
    return arr;
}

TokenArray *tokenize_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    StrBuf buf;
    sb_init(&buf);
    int ch; /* int, so EOF is distinguishable from byte 0xff */
    while ((ch = fgetc(f)) != EOF) {
        if (ch == '\0') ch = ' ';
        sb_putc(&buf, (char)ch);
    }
    fclose(f);
    char *src = xstrndup(buf.data, buf.len);
    sb_free(&buf);
    char *file = xstrdup(path);
    diag_register_source(file, src);
    return tokenize_string(file, src);
}

const char *token_kind_name(TokenKind kind) {
    switch (kind) {
    case TK_IDENT: return "IDENT";
    case TK_KEYWORD: return "KEYWORD";
    case TK_NUM: return "NUMBER";
    case TK_CHAR: return "CHAR";
    case TK_STR: return "STRING";
    case TK_PUNCT: return "PUNCT";
    case TK_EOF: return "EOF";
    }
    return "?";
}

void print_tokens(const TokenArray *toks) {
    for (int i = 0; i < toks->count; i++) {
        const Token *t = &toks->tokens[i];
        printf("%d:%d\t%-8s", t->loc.line, t->loc.col, token_kind_name(t->kind));
        if (t->kind == TK_NUM || t->kind == TK_CHAR) printf("%s (%lld)\n", t->text, t->ival);
        else printf("%s\n", t->text);
    }
}
