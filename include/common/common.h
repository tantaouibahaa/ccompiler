#ifndef COMMON_H
#define COMMON_H

#include <stdarg.h>
#include <stddef.h>

/* ---- Memory: a single process-wide arena, released by arena_free_all() ---- */
void *xalloc(size_t size); /* zero-initialised, never returns NULL */
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
char *xformat(const char *fmt, ...);
void arena_free_all(void);

/* ---- Growable pointer vector (arena-backed) ---- */
typedef struct {
    void **items;
    int len;
    int cap;
} PtrVec;

void vec_push(PtrVec *v, void *item);

/* ---- Growable string buffer (malloc-backed; call sb_free) ---- */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_putc(StrBuf *sb, char c);
void sb_puts(StrBuf *sb, const char *s);
void sb_printf(StrBuf *sb, const char *fmt, ...);
void sb_vprintf(StrBuf *sb, const char *fmt, va_list ap);
void sb_free(StrBuf *sb);

/* ---- Diagnostics ---- */
typedef struct {
    const char *file;
    int line;
    int col;
} SrcLoc;

/* Registers the text of a source file so diagnostics can show the line. */
void diag_register_source(const char *file, const char *text);
void error_at(SrcLoc loc, const char *fmt, ...);
void warning_at(SrcLoc loc, const char *fmt, ...);
_Noreturn void fatal(const char *fmt, ...);
int error_count(void);

#endif
