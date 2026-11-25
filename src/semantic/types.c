#include "../../include/semantic/types.h"

#include <string.h>

static Type void_t = {TY_VOID, 1, 1, NULL, 0, NULL, NULL, 0, 0, 0};
static Type char_t = {TY_CHAR, 1, 1, NULL, 0, NULL, NULL, 0, 0, 0};
static Type int_t = {TY_INT, 4, 4, NULL, 0, NULL, NULL, 0, 0, 0};
static Type long_t = {TY_LONG, 8, 8, NULL, 0, NULL, NULL, 0, 0, 0};

Type *ty_void = &void_t;
Type *ty_char = &char_t;
Type *ty_int = &int_t;
Type *ty_long = &long_t;

Type *pointer_to(Type *base) {
    Type *t = xalloc(sizeof(Type));
    t->kind = TY_PTR;
    t->size = 8;
    t->align = 8;
    t->base = base;
    return t;
}

Type *array_of(Type *base, long len) {
    Type *t = xalloc(sizeof(Type));
    t->kind = TY_ARRAY;
    t->base = base;
    t->array_len = len;
    t->size = (len < 0 || base->size < 0) ? -1 : base->size * len;
    t->align = base->align;
    return t;
}

Type *func_type(Type *ret, Type **params, int nparams, int variadic, int has_proto) {
    Type *t = xalloc(sizeof(Type));
    t->kind = TY_FUNC;
    t->size = 1;
    t->align = 1;
    t->ret = ret;
    t->params = params;
    t->nparams = nparams;
    t->variadic = variadic;
    t->has_proto = has_proto;
    return t;
}

int is_integer(const Type *t) { return t->kind == TY_CHAR || t->kind == TY_INT || t->kind == TY_LONG; }
int is_pointer(const Type *t) { return t->kind == TY_PTR; }
int is_scalar(const Type *t) { return is_integer(t) || is_pointer(t); }

int types_compatible(const Type *a, const Type *b) {
    if (a == b) return 1;
    if (a->kind != b->kind) return 0;
    switch (a->kind) {
    case TY_VOID:
    case TY_CHAR:
    case TY_INT:
    case TY_LONG:
        return 1;
    case TY_PTR:
        return types_compatible(a->base, b->base);
    case TY_ARRAY:
        if (a->array_len >= 0 && b->array_len >= 0 && a->array_len != b->array_len) return 0;
        return types_compatible(a->base, b->base);
    case TY_FUNC:
        if (!types_compatible(a->ret, b->ret)) return 0;
        if (!a->has_proto || !b->has_proto) return 1;
        if (a->nparams != b->nparams || a->variadic != b->variadic) return 0;
        for (int i = 0; i < a->nparams; i++)
            if (!types_compatible(a->params[i], b->params[i])) return 0;
        return 1;
    }
    return 0;
}

Type *promote(Type *t) {
    if (t->kind == TY_CHAR) return ty_int;
    return t;
}

Type *result_type(const Type *a, const Type *b) {
    if (a->kind == TY_LONG || b->kind == TY_LONG) return ty_long;
    return ty_int;
}

static void type_spell(StrBuf *sb, const Type *t) {
    switch (t->kind) {
    case TY_VOID: sb_puts(sb, "void"); break;
    case TY_CHAR: sb_puts(sb, "char"); break;
    case TY_INT: sb_puts(sb, "int"); break;
    case TY_LONG: sb_puts(sb, "long"); break;
    case TY_PTR:
        type_spell(sb, t->base);
        sb_puts(sb, t->base->kind == TY_PTR ? "*" : " *");
        break;
    case TY_ARRAY:
        type_spell(sb, t->base);
        if (t->array_len >= 0) sb_printf(sb, "[%ld]", t->array_len);
        else sb_puts(sb, "[]");
        break;
    case TY_FUNC:
        type_spell(sb, t->ret);
        sb_puts(sb, " (");
        for (int i = 0; i < t->nparams; i++) {
            if (i) sb_puts(sb, ", ");
            type_spell(sb, t->params[i]);
        }
        if (t->variadic) sb_puts(sb, t->nparams ? ", ..." : "...");
        else if (t->nparams == 0 && t->has_proto) sb_puts(sb, "void");
        sb_puts(sb, ")");
        break;
    }
}

const char *type_name(const Type *t) {
    StrBuf sb;
    sb_init(&sb);
    type_spell(&sb, t);
    char *s = xstrdup(sb.data);
    sb_free(&sb);
    return s;
}
