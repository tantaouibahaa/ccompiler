#ifndef TYPES_H
#define TYPES_H

#include "../common/common.h"

typedef enum {
    TY_VOID,
    TY_CHAR,  /* signed 8-bit */
    TY_INT,   /* 32-bit */
    TY_LONG,  /* 64-bit */
    TY_PTR,
    TY_ARRAY,
    TY_FUNC
} TypeKind;

typedef struct Type Type;
struct Type {
    TypeKind kind;
    long size;       /* sizeof; -1 for incomplete arrays */
    int align;
    Type *base;      /* pointee / element type */
    long array_len;  /* TY_ARRAY: number of elements, -1 if unknown */
    /* TY_FUNC */
    Type *ret;
    Type **params;
    int nparams;
    int variadic;
    int has_proto;   /* 0 for old-style 'int f()' declarations */
};

extern Type *ty_void;
extern Type *ty_char;
extern Type *ty_int;
extern Type *ty_long;

Type *pointer_to(Type *base);
Type *array_of(Type *base, long len);
Type *func_type(Type *ret, Type **params, int nparams, int variadic, int has_proto);

int is_integer(const Type *t);
int is_pointer(const Type *t); /* TY_PTR only */
int is_scalar(const Type *t);  /* integer or pointer */

/* Structural type equality (ignoring qualifiers, which are not tracked). */
int types_compatible(const Type *a, const Type *b);

/* Result type of the usual arithmetic conversions for integer operands. */
Type *result_type(const Type *a, const Type *b);

/* Integer promotion: char -> int, others unchanged. */
Type *promote(Type *t);

/* Human-readable spelling, e.g. "int *", "char [4]". */
const char *type_name(const Type *t);

#endif
