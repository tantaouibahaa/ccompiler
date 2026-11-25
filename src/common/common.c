#include "../../include/common/common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Arena                                                               */
/* ------------------------------------------------------------------ */

typedef struct Block {
    struct Block *next;
    size_t used;
    size_t cap;
    _Alignas(16) unsigned char data[];
} Block;

static Block *arena_head;

void *xalloc(size_t size) {
    size = (size + 15) & ~(size_t)15;
    if (size == 0) size = 16;
    if (!arena_head || arena_head->used + size > arena_head->cap) {
        size_t cap = size > 65536 ? size : 65536;
        Block *b = malloc(sizeof(Block) + cap);
        if (!b) fatal("out of memory");
        b->next = arena_head;
        b->used = 0;
        b->cap = cap;
        arena_head = b;
    }
    void *p = arena_head->data + arena_head->used;
    arena_head->used += size;
    memset(p, 0, size);
    return p;
}

char *xstrndup(const char *s, size_t n) {
    char *p = xalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

char *xstrdup(const char *s) { return xstrndup(s, strlen(s)); }

char *xformat(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    char *p = xalloc((size_t)n + 1);
    vsnprintf(p, (size_t)n + 1, fmt, ap2);
    va_end(ap2);
    return p;
}

void arena_free_all(void) {
    while (arena_head) {
        Block *next = arena_head->next;
        free(arena_head);
        arena_head = next;
    }
}

/* ------------------------------------------------------------------ */
/* Vectors and string buffers                                          */
/* ------------------------------------------------------------------ */

void vec_push(PtrVec *v, void *item) {
    if (v->len == v->cap) {
        int cap = v->cap ? v->cap * 2 : 8;
        void **items = xalloc(sizeof(void *) * (size_t)cap);
        if (v->len) memcpy(items, v->items, sizeof(void *) * (size_t)v->len);
        v->items = items;
        v->cap = cap;
    }
    v->items[v->len++] = item;
}

void sb_init(StrBuf *sb) {
    sb->cap = 256;
    sb->len = 0;
    sb->data = malloc(sb->cap);
    if (!sb->data) fatal("out of memory");
    sb->data[0] = '\0';
}

static void sb_reserve(StrBuf *sb, size_t extra) {
    if (sb->len + extra + 1 <= sb->cap) return;
    while (sb->len + extra + 1 > sb->cap) sb->cap *= 2;
    char *p = realloc(sb->data, sb->cap);
    if (!p) fatal("out of memory");
    sb->data = p;
}

void sb_putc(StrBuf *sb, char c) {
    sb_reserve(sb, 1);
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

void sb_puts(StrBuf *sb, const char *s) {
    size_t n = strlen(s);
    sb_reserve(sb, n);
    memcpy(sb->data + sb->len, s, n + 1);
    sb->len += n;
}

void sb_vprintf(StrBuf *sb, const char *fmt, va_list ap) {
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    sb_reserve(sb, (size_t)n);
    vsnprintf(sb->data + sb->len, (size_t)n + 1, fmt, ap2);
    va_end(ap2);
    sb->len += (size_t)n;
}

void sb_printf(StrBuf *sb, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    sb_vprintf(sb, fmt, ap);
    va_end(ap);
}

void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->cap = 0;
}

/* ------------------------------------------------------------------ */
/* Diagnostics                                                         */
/* ------------------------------------------------------------------ */

#define MAX_SOURCES 16
static struct {
    const char *file;
    const char *text;
} sources[MAX_SOURCES];
static int nsources;
static int nerrors;

void diag_register_source(const char *file, const char *text) {
    if (nsources < MAX_SOURCES) {
        sources[nsources].file = file;
        sources[nsources].text = text;
        nsources++;
    }
}

static void show_line(SrcLoc loc) {
    for (int i = 0; i < nsources; i++) {
        if (strcmp(sources[i].file, loc.file) != 0) continue;
        const char *p = sources[i].text;
        for (int line = 1; line < loc.line && *p; p++)
            if (*p == '\n') line++;
        const char *end = strchr(p, '\n');
        int len = end ? (int)(end - p) : (int)strlen(p);
        fprintf(stderr, "  %.*s\n  ", len, p);
        for (int c = 1; c < loc.col && c <= len; c++) fputc(p[c - 1] == '\t' ? '\t' : ' ', stderr);
        fputs("^\n", stderr);
        return;
    }
}

static void report(SrcLoc loc, const char *kind, const char *fmt, va_list ap) {
    fprintf(stderr, "%s:%d:%d: %s: ", loc.file ? loc.file : "<input>", loc.line, loc.col, kind);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    if (loc.file && loc.line > 0) show_line(loc);
}

void error_at(SrcLoc loc, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    report(loc, "error", fmt, ap);
    va_end(ap);
    if (++nerrors >= 50) {
        fprintf(stderr, "too many errors, stopping\n");
        exit(1);
    }
}

void warning_at(SrcLoc loc, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    report(loc, "warning", fmt, ap);
    va_end(ap);
}

_Noreturn void fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("ccompiler: fatal error: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

int error_count(void) { return nerrors; }
