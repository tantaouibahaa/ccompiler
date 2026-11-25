#include "../../include/semantic/semantic.h"

#include <string.h>

typedef struct Scope {
    struct Scope *parent;
    PtrVec objs;
} Scope;

static Scope *scope;
static Scope *global_scope;
static Program *program;
static Obj *cur_fn;
static int local_counter;
static int static_counter;

/* ------------------------------------------------------------------ */
/* Scopes                                                              */
/* ------------------------------------------------------------------ */

static void enter_scope(void) {
    Scope *s = xalloc(sizeof(Scope));
    s->parent = scope;
    scope = s;
}

static void leave_scope(void) { scope = scope->parent; }

static Obj *find_in(Scope *s, const char *name) {
    for (int i = s->objs.len - 1; i >= 0; i--) {
        Obj *o = s->objs.items[i];
        if (strcmp(o->name, name) == 0) return o;
    }
    return NULL;
}

static Obj *lookup(const char *name) {
    for (Scope *s = scope; s; s = s->parent) {
        Obj *o = find_in(s, name);
        if (o) return o;
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static Node *check_expr(Node *n);

static Node *make_cast(Node *n, Type *ty) {
    if (n->ty == ty) return n;
    Node *c = new_node(ND_CAST, n->loc);
    c->lhs = n;
    c->decl_ty = ty;
    c->ty = ty;
    return c;
}

/* Marks an expression whose error has been reported; later checks that
 * involve it stay silent to avoid cascades. */
static Node *poison(Node *n) {
    n->poisoned = 1;
    n->ty = ty_int;
    return n;
}

static Node *make_num(long long v, Type *ty, SrcLoc loc) {
    Node *n = new_node(ND_NUM, loc);
    n->ival = v;
    n->ty = ty;
    return n;
}

/* Array-to-pointer decay; functions may not be used as values. */
static Node *rvalue(Node *n) {
    if (n->ty->kind == TY_ARRAY) {
        Node *a = new_node(ND_ADDR, n->loc);
        a->lhs = n;
        a->ty = pointer_to(n->ty->base);
        return a;
    }
    if (n->ty->kind == TY_FUNC) {
        error_at(n->loc, "function '%s' used as a value (function pointers are not supported)",
                 n->name ? n->name : "?");
        n->ty = ty_int;
    }
    return n;
}

static Node *checked_rvalue(Node *n) { return rvalue(check_expr(n)); }

static int is_lvalue(Node *n) {
    if (n->kind == ND_VAR) return n->var && !n->var->is_function;
    return n->kind == ND_DEREF;
}

static int is_null_const(Node *n) {
    long long v;
    return is_integer(n->ty) && const_eval(n, &v) && v == 0;
}

static int pointee_compatible(Type *a, Type *b) {
    return a->base->kind == TY_VOID || b->base->kind == TY_VOID || types_compatible(a->base, b->base);
}

/* Converts an rvalue to 'to' as if by assignment; ctx is e.g. "assigning to". */
static Node *assign_convert(Node *e, Type *to, const char *ctx) {
    Type *from = e->ty;
    if (e->poisoned) {
        Node *c = make_cast(e, to);
        c->poisoned = 1;
        return c;
    }
    if (from->kind == TY_VOID) {
        error_at(e->loc, "%s '%s' from incompatible type 'void'", ctx, type_name(to));
        return make_cast(make_num(0, ty_int, e->loc), to);
    }
    if (is_integer(to) && is_integer(from)) return make_cast(e, to);
    if (is_pointer(to) && is_pointer(from)) {
        if (!pointee_compatible(to, from))
            error_at(e->loc, "incompatible pointer types %s '%s' from '%s'", ctx, type_name(to), type_name(from));
        return make_cast(e, to);
    }
    if (is_pointer(to) && is_integer(from)) {
        if (!is_null_const(e))
            error_at(e->loc, "incompatible integer to pointer conversion %s '%s' from '%s'", ctx, type_name(to),
                     type_name(from));
        return make_cast(e, to);
    }
    if (is_integer(to) && is_pointer(from)) {
        error_at(e->loc, "incompatible pointer to integer conversion %s '%s' from '%s'", ctx, type_name(to),
                 type_name(from));
        return make_cast(e, to);
    }
    error_at(e->loc, "%s '%s' from incompatible type '%s'", ctx, type_name(to), type_name(from));
    return e;
}

static Node *check_scalar_cond(Node *n) {
    Node *e = checked_rvalue(n);
    if (!e->poisoned && !is_scalar(e->ty)) {
        error_at(e->loc, "expression of type '%s' used where a scalar is required", type_name(e->ty));
        e->ty = ty_int;
    }
    return e;
}

static void invalid_operands(Node *n, Type *a, Type *b) {
    error_at(n->loc, "invalid operands to binary expression ('%s' and '%s')", type_name(a), type_name(b));
    poison(n);
}

/* ------------------------------------------------------------------ */
/* Expressions                                                         */
/* ------------------------------------------------------------------ */

static void require_modifiable(Node *e, const char *what) {
    if (e->poisoned) return;
    if (!is_lvalue(e)) {
        error_at(e->loc, "expression is not assignable (%s requires an lvalue)", what);
    } else if (e->ty->kind == TY_ARRAY) {
        error_at(e->loc, "array type '%s' is not assignable", type_name(e->ty));
    }
}

static Node *check_call(Node *n) {
    Obj *fn = lookup(n->name);
    for (int i = 0; i < n->items.len; i++) n->items.items[i] = checked_rvalue(n->items.items[i]);
    n->ty = ty_int;
    if (!fn) {
        error_at(n->loc, "call to undeclared function '%s'", n->name);
        return poison(n);
    }
    if (!fn->is_function) {
        error_at(n->loc, "called object '%s' is not a function (type '%s')", n->name, type_name(fn->ty));
        return poison(n);
    }
    fn->is_used = 1;
    n->var = fn;
    Type *ft = fn->ty;
    n->ty = ft->ret;
    int nargs = n->items.len;
    if (ft->has_proto) {
        if (nargs < ft->nparams) {
            error_at(n->loc, "too few arguments to function call '%s', expected %s%d, have %d", n->name,
                     ft->variadic ? "at least " : "", ft->nparams, nargs);
            return n;
        }
        if (nargs > ft->nparams && !ft->variadic) {
            error_at(n->loc, "too many arguments to function call '%s', expected %d, have %d", n->name,
                     ft->nparams, nargs);
            return n;
        }
    }
    for (int i = 0; i < nargs; i++) {
        Node *a = n->items.items[i];
        if (ft->has_proto && i < ft->nparams) {
            n->items.items[i] = assign_convert(a, ft->params[i], "passing");
        } else {
            /* default argument promotions */
            if (a->ty->kind == TY_VOID) {
                error_at(a->loc, "argument may not have 'void' type");
                continue;
            }
            n->items.items[i] = make_cast(a, promote(a->ty));
        }
    }
    return n;
}

/* Builds pointer +/- integer. */
static Node *ptr_arith(NodeKind kind, Node *ptr, Node *idx, SrcLoc loc) {
    if (ptr->ty->base->kind == TY_VOID) error_at(loc, "arithmetic on a pointer to void");
    Node *n = new_node(kind, loc);
    n->lhs = ptr;
    n->rhs = make_cast(idx, ty_long);
    n->ty = ptr->ty;
    return n;
}

static Node *check_binary(Node *n) {
    Node *l = checked_rvalue(n->lhs);
    Node *r = checked_rvalue(n->rhs);
    Type *lt = l->ty, *rt = r->ty;
    n->lhs = l;
    n->rhs = r;
    n->ty = ty_int;
    if (l->poisoned || r->poisoned) return poison(n);

    switch (n->kind) {
    case ND_ADD:
        if (is_integer(lt) && is_integer(rt)) break;
        if (is_pointer(lt) && is_integer(rt)) return ptr_arith(ND_PTR_ADD, l, r, n->loc);
        if (is_integer(lt) && is_pointer(rt)) return ptr_arith(ND_PTR_ADD, r, l, n->loc);
        invalid_operands(n, lt, rt);
        return n;
    case ND_SUB:
        if (is_integer(lt) && is_integer(rt)) break;
        if (is_pointer(lt) && is_integer(rt)) return ptr_arith(ND_PTR_SUB, l, r, n->loc);
        if (is_pointer(lt) && is_pointer(rt)) {
            if (!types_compatible(lt->base, rt->base))
                error_at(n->loc, "'%s' and '%s' are not pointers to compatible types", type_name(lt),
                         type_name(rt));
            else if (lt->base->kind == TY_VOID)
                error_at(n->loc, "arithmetic on a pointer to void");
            n->kind = ND_PTR_DIFF;
            n->ty = ty_long;
            return n;
        }
        invalid_operands(n, lt, rt);
        return n;
    case ND_MUL: case ND_DIV: case ND_MOD: case ND_BITAND: case ND_BITOR: case ND_BITXOR:
        if (is_integer(lt) && is_integer(rt)) break;
        invalid_operands(n, lt, rt);
        return n;
    case ND_SHL: case ND_SHR:
        if (!is_integer(lt) || !is_integer(rt)) {
            invalid_operands(n, lt, rt);
            return n;
        }
        n->ty = promote(lt);
        n->lhs = make_cast(l, n->ty);
        n->rhs = make_cast(r, n->ty);
        return n;
    case ND_EQ: case ND_NE: case ND_LT: case ND_LE: case ND_GT: case ND_GE:
        if (is_integer(lt) && is_integer(rt)) {
            Type *t = result_type(promote(lt), promote(rt));
            n->lhs = make_cast(l, t);
            n->rhs = make_cast(r, t);
            return n;
        }
        if (is_pointer(lt) && is_pointer(rt)) {
            if (!pointee_compatible(lt, rt))
                error_at(n->loc, "comparison of distinct pointer types ('%s' and '%s')", type_name(lt),
                         type_name(rt));
            return n;
        }
        if (is_pointer(lt) && is_null_const(r)) {
            n->rhs = make_cast(r, lt);
            return n;
        }
        if (is_pointer(rt) && is_null_const(l)) {
            n->lhs = make_cast(l, rt);
            return n;
        }
        error_at(n->loc, "comparison between pointer and integer ('%s' and '%s')", type_name(lt), type_name(rt));
        return n;
    case ND_LOGAND: case ND_LOGOR:
        if (!is_scalar(lt) || !is_scalar(rt)) invalid_operands(n, lt, rt);
        return n;
    default:
        return n;
    }
    /* usual arithmetic conversions */
    Type *t = result_type(promote(lt), promote(rt));
    n->lhs = make_cast(l, t);
    n->rhs = make_cast(r, t);
    n->ty = t;
    return n;
}

static Node *check_expr(Node *n) {
    switch (n->kind) {
    case ND_NUM:
        if (!n->ty) n->ty = ty_int;
        return n;
    case ND_STR:
        n->ty = array_of(ty_char, n->str_len + 1);
        return n;
    case ND_VAR: {
        Obj *o = lookup(n->name);
        if (!o) {
            error_at(n->loc, "use of undeclared identifier '%s'", n->name);
            return poison(n);
        }
        o->is_used = 1;
        n->var = o;
        n->ty = o->ty;
        return n;
    }
    case ND_CALL:
        return check_call(n);
    case ND_NEG:
    case ND_BITNOT: {
        Node *e = checked_rvalue(n->lhs);
        n->ty = ty_int;
        n->lhs = e;
        if (e->poisoned) return poison(n);
        if (!is_integer(e->ty)) {
            error_at(n->loc, "invalid argument type '%s' to unary expression", type_name(e->ty));
            return poison(n);
        }
        n->ty = promote(e->ty);
        n->lhs = make_cast(e, n->ty);
        return n;
    }
    case ND_NOT: {
        n->lhs = check_scalar_cond(n->lhs);
        n->ty = ty_int;
        return n;
    }
    case ND_ADDR: {
        Node *e = check_expr(n->lhs);
        n->lhs = e;
        if (e->ty->kind == TY_FUNC) {
            error_at(n->loc, "taking the address of a function is not supported");
            n->ty = pointer_to(ty_int);
            return n;
        }
        if (!is_lvalue(e) && e->kind != ND_STR)
            error_at(n->loc, "cannot take the address of an rvalue of type '%s'", type_name(e->ty));
        n->ty = pointer_to(e->ty);
        return n;
    }
    case ND_DEREF: {
        Node *e = checked_rvalue(n->lhs);
        n->lhs = e;
        if (e->poisoned) return poison(n);
        if (!is_pointer(e->ty)) {
            error_at(n->loc, "indirection requires pointer operand ('%s' invalid)", type_name(e->ty));
            return poison(n);
        }
        if (e->ty->base->kind == TY_VOID) {
            error_at(n->loc, "dereferencing a 'void *' pointer");
            return poison(n);
        }
        n->ty = e->ty->base;
        return n;
    }
    case ND_INDEX: {
        Node *a = checked_rvalue(n->lhs);
        Node *i = checked_rvalue(n->rhs);
        if (is_integer(a->ty) && is_pointer(i->ty)) {
            Node *tmp = a;
            a = i;
            i = tmp;
        }
        Node *d = new_node(ND_DEREF, n->loc);
        d->ty = ty_int;
        d->lhs = a;
        if (a->poisoned || i->poisoned) return poison(d);
        if (!is_pointer(a->ty)) {
            error_at(n->loc, "subscripted value is not an array or pointer (type '%s')", type_name(a->ty));
            return poison(d);
        }
        if (!is_integer(i->ty)) {
            error_at(i->loc, "array subscript is not an integer");
            return poison(d);
        }
        d->lhs = ptr_arith(ND_PTR_ADD, a, i, n->loc);
        d->ty = a->ty->base;
        if (d->ty->kind == TY_VOID) {
            error_at(n->loc, "subscript of a 'void *' pointer");
            d->ty = ty_int;
        }
        return d;
    }
    case ND_PREINC: case ND_PREDEC: case ND_POSTINC: case ND_POSTDEC: {
        Node *e = check_expr(n->lhs);
        n->lhs = e;
        n->ty = e->ty;
        const char *what = (n->kind == ND_PREINC || n->kind == ND_POSTINC) ? "increment" : "decrement";
        require_modifiable(e, what);
        if (e->poisoned) return poison(n);
        if (!is_scalar(e->ty)) {
            error_at(n->loc, "cannot %s value of type '%s'", what, type_name(e->ty));
            n->ty = ty_int;
        } else if (is_pointer(e->ty) && e->ty->base->kind == TY_VOID) {
            error_at(n->loc, "arithmetic on a pointer to void");
        }
        return n;
    }
    case ND_ADD: case ND_SUB: case ND_MUL: case ND_DIV: case ND_MOD: case ND_SHL: case ND_SHR:
    case ND_BITAND: case ND_BITOR: case ND_BITXOR: case ND_EQ: case ND_NE: case ND_LT: case ND_LE:
    case ND_GT: case ND_GE: case ND_LOGAND: case ND_LOGOR:
        if (n->kind == ND_LOGAND || n->kind == ND_LOGOR) {
            n->lhs = check_scalar_cond(n->lhs);
            n->rhs = check_scalar_cond(n->rhs);
            n->ty = ty_int;
            return n;
        }
        return check_binary(n);
    case ND_ASSIGN: {
        Node *l = check_expr(n->lhs);
        n->lhs = l;
        require_modifiable(l, "assignment");
        n->ty = l->ty;
        Node *r = checked_rvalue(n->rhs);
        if (l->ty->kind == TY_ARRAY || l->ty->kind == TY_FUNC) {
            n->rhs = r;
            n->ty = ty_int;
            return n;
        }
        n->rhs = assign_convert(r, l->ty, "assigning to");
        return n;
    }
    case ND_ASSIGN_OP: {
        Node *l = check_expr(n->lhs);
        Node *r = checked_rvalue(n->rhs);
        n->lhs = l;
        n->rhs = r;
        n->ty = l->ty;
        require_modifiable(l, "compound assignment");
        if (l->poisoned || r->poisoned) return poison(n);
        if (is_pointer(l->ty) && is_integer(r->ty) && (n->op == ND_ADD || n->op == ND_SUB)) {
            if (l->ty->base->kind == TY_VOID) error_at(n->loc, "arithmetic on a pointer to void");
            n->rhs = make_cast(r, ty_long);
            n->op_ty = l->ty;
            return n;
        }
        if (is_integer(l->ty) && is_integer(r->ty)) {
            if (n->op == ND_SHL || n->op == ND_SHR) n->op_ty = promote(l->ty);
            else n->op_ty = result_type(promote(l->ty), promote(r->ty));
            n->rhs = make_cast(r, n->op_ty);
            return n;
        }
        invalid_operands(n, l->ty, r->ty);
        n->op_ty = ty_int;
        n->ty = ty_int;
        return n;
    }
    case ND_COND: {
        n->cond = check_scalar_cond(n->cond);
        Node *a = checked_rvalue(n->then);
        Node *b = checked_rvalue(n->els);
        n->then = a;
        n->els = b;
        if (is_integer(a->ty) && is_integer(b->ty)) {
            n->ty = result_type(promote(a->ty), promote(b->ty));
            n->then = make_cast(a, n->ty);
            n->els = make_cast(b, n->ty);
        } else if (is_pointer(a->ty) && is_pointer(b->ty)) {
            if (!pointee_compatible(a->ty, b->ty))
                error_at(n->loc, "pointer type mismatch ('%s' and '%s')", type_name(a->ty), type_name(b->ty));
            n->ty = a->ty->base->kind == TY_VOID ? a->ty : b->ty;
            n->then = make_cast(a, n->ty);
            n->els = make_cast(b, n->ty);
        } else if (is_pointer(a->ty) && is_null_const(b)) {
            n->ty = a->ty;
            n->els = make_cast(b, n->ty);
        } else if (is_pointer(b->ty) && is_null_const(a)) {
            n->ty = b->ty;
            n->then = make_cast(a, n->ty);
        } else if (a->ty->kind == TY_VOID && b->ty->kind == TY_VOID) {
            n->ty = ty_void;
        } else {
            error_at(n->loc, "incompatible operand types ('%s' and '%s')", type_name(a->ty), type_name(b->ty));
            n->ty = ty_int;
        }
        return n;
    }
    case ND_COMMA:
        n->lhs = checked_rvalue(n->lhs);
        n->rhs = checked_rvalue(n->rhs);
        n->ty = n->rhs->ty;
        return n;
    case ND_CAST: {
        Node *e = checked_rvalue(n->lhs);
        n->lhs = e;
        if (!n->decl_ty) { /* unary plus */
            if (!is_integer(e->ty)) {
                error_at(n->loc, "invalid argument type '%s' to unary expression", type_name(e->ty));
                n->decl_ty = ty_int;
            } else {
                n->decl_ty = promote(e->ty);
            }
        }
        n->ty = n->decl_ty;
        if (n->ty->kind == TY_VOID) return n;
        if (!is_scalar(n->ty)) {
            error_at(n->loc, "cannot cast to non-scalar type '%s'", type_name(n->ty));
            n->ty = ty_int;
        } else if (!is_scalar(e->ty)) {
            error_at(n->loc, "cannot cast from type '%s' to '%s'", type_name(e->ty), type_name(n->ty));
        }
        return n;
    }
    case ND_SIZEOF_TYPE:
    case ND_SIZEOF_EXPR: {
        Type *t;
        if (n->kind == ND_SIZEOF_TYPE) {
            t = n->decl_ty;
        } else {
            Node *e = check_expr(n->lhs);
            t = e->ty;
        }
        long size = t->size;
        if (t->kind == TY_VOID || t->kind == TY_FUNC || size < 0) {
            error_at(n->loc, "invalid application of 'sizeof' to an incomplete type '%s'", type_name(t));
            size = 1;
        }
        return make_num(size, ty_long, n->loc);
    }
    default:
        error_at(n->loc, "unexpected %s node in expression", node_kind_name(n->kind));
        n->ty = ty_int;
        return n;
    }
}

/* ------------------------------------------------------------------ */
/* Declarations                                                        */
/* ------------------------------------------------------------------ */

static void declare_function(Node *n) {
    Obj *fn = find_in(global_scope, n->name);
    if (fn) {
        if (!fn->is_function) {
            error_at(n->loc, "redefinition of '%s' as a different kind of symbol", n->name);
            n->var = NULL;
            return;
        }
        if (!types_compatible(fn->ty, n->decl_ty)) {
            error_at(n->loc, "conflicting types for '%s' (previously '%s', now '%s')", n->name,
                     type_name(fn->ty), type_name(n->decl_ty));
        } else if (n->decl_ty->has_proto && (!fn->ty->has_proto || n->body)) {
            fn->ty = n->decl_ty;
        }
        if (n->storage == ST_STATIC) fn->is_static = 1;
    } else {
        fn = xalloc(sizeof(Obj));
        fn->name = n->name;
        fn->ty = n->decl_ty;
        fn->loc = n->loc;
        fn->is_function = 1;
        fn->is_global = 1;
        fn->is_static = n->storage == ST_STATIC;
        fn->ir_name = xformat("@%s", n->name);
        vec_push(&global_scope->objs, fn);
        vec_push(&program->functions, fn);
    }
    if (n->body) {
        if (fn->is_defined) {
            error_at(n->loc, "redefinition of function '%s'", n->name);
            n->var = NULL;
            return;
        }
        fn->is_defined = 1;
        fn->body = n->body;
        fn->ty = n->decl_ty;
    }
    n->var = fn;
}

static long init_list_len(Type *ty, Node *init) {
    if (init->kind == ND_INIT_LIST) return init->items.len;
    if (init->kind == ND_STR && ty->base->kind == TY_CHAR) return init->str_len + 1;
    return -1;
}

/* Completes 'int a[] = {...}' / 'char s[] = "..."'. */
static Type *complete_array(Type *ty, Node *init, SrcLoc loc) {
    if (ty->kind != TY_ARRAY || ty->array_len >= 0) return ty;
    if (!init) {
        error_at(loc, "definition of variable with array type needs an explicit size or an initializer");
        return array_of(ty->base, 1);
    }
    long len = init_list_len(ty, init);
    if (len < 0) {
        error_at(init->loc, "array initializer must be an initializer list or string literal");
        len = 1;
    }
    if (len == 0) {
        error_at(init->loc, "zero-length arrays are not supported");
        len = 1;
    }
    return array_of(ty->base, len);
}

/* Validates an initializer for a variable of type ty. For constant (global
 * or static) initializers every scalar must fold to a constant. Returns the
 * initializer with conversions applied. */
static Node *check_init(Type *ty, Node *init, int constant) {
    if (ty->kind == TY_ARRAY) {
        if (init->kind == ND_STR && ty->base->kind == TY_CHAR) {
            if (init->str_len > ty->array_len) error_at(init->loc, "initializer-string for char array is too long");
            init->ty = array_of(ty_char, init->str_len + 1);
            return init;
        }
        if (init->kind != ND_INIT_LIST) {
            error_at(init->loc, "array initializer must be an initializer list%s",
                     ty->base->kind == TY_CHAR ? " or string literal" : "");
            return init;
        }
        if (init->items.len > ty->array_len) {
            error_at(((Node *)init->items.items[ty->array_len])->loc, "excess elements in array initializer");
            init->items.len = (int)ty->array_len;
        }
        for (int i = 0; i < init->items.len; i++)
            init->items.items[i] = check_init(ty->base, init->items.items[i], constant);
        init->ty = ty;
        return init;
    }
    if (init->kind == ND_INIT_LIST) {
        if (init->items.len != 1) {
            error_at(init->loc, init->items.len ? "excess elements in scalar initializer"
                                                : "scalar initializer cannot be empty");
            return make_num(0, ty, init->loc);
        }
        return check_init(ty, init->items.items[0], constant);
    }
    if (constant && is_pointer(ty) && init->kind == ND_STR) {
        if (ty->base->kind != TY_CHAR && ty->base->kind != TY_VOID)
            error_at(init->loc, "incompatible pointer types initializing '%s' from a string literal",
                     type_name(ty));
        init->ty = array_of(ty_char, init->str_len + 1);
        return init;
    }
    Node *e = assign_convert(checked_rvalue(init), ty, "initializing");
    if (constant) {
        long long v;
        if (!const_eval(e, &v)) {
            error_at(init->loc, "initializer element is not a compile-time constant");
            return make_num(0, is_pointer(ty) ? ty_long : ty, init->loc);
        }
        return make_num(v, ty, init->loc);
    }
    return e;
}

static void check_var_type(Type *ty, const char *name, SrcLoc loc) {
    Type *t = ty;
    while (t->kind == TY_ARRAY) t = t->base;
    if (t->kind == TY_VOID) error_at(loc, "variable '%s' has incomplete type '%s'", name, type_name(ty));
}

static void declare_global(Node *n) {
    Type *ty = n->decl_ty;
    check_var_type(ty, n->name, n->loc);
    int is_extern = n->storage == ST_EXTERN && !n->init;
    if (!is_extern) ty = complete_array(ty, n->init, n->loc);
    Obj *g = find_in(global_scope, n->name);
    if (g) {
        if (g->is_function) {
            error_at(n->loc, "redefinition of '%s' as a different kind of symbol", n->name);
            return;
        }
        if (!types_compatible(g->ty, ty)) {
            error_at(n->loc, "conflicting types for '%s' (previously '%s', now '%s')", n->name, type_name(g->ty),
                     type_name(ty));
            return;
        }
        if (g->ty->kind == TY_ARRAY && g->ty->array_len < 0) g->ty = ty;
        if (n->init && g->init) {
            error_at(n->loc, "redefinition of '%s'", n->name);
            return;
        }
    } else {
        g = xalloc(sizeof(Obj));
        g->name = n->name;
        g->ty = ty;
        g->loc = n->loc;
        g->is_global = 1;
        g->is_static = n->storage == ST_STATIC;
        g->ir_name = xformat("@%s", n->name);
        vec_push(&global_scope->objs, g);
        vec_push(&program->globals, g);
    }
    n->var = g;
    if (!is_extern) g->is_defined = 1;
    if (n->init) g->init = check_init(g->ty, n->init, 1);
}

static Obj *new_local(const char *name, Type *ty, SrcLoc loc) {
    if (find_in(scope, name)) error_at(loc, "redefinition of '%s'", name);
    Obj *o = xalloc(sizeof(Obj));
    o->name = xstrdup(name);
    o->ty = ty;
    o->loc = loc;
    o->ir_name = xformat("%%%s.%d", name, ++local_counter);
    vec_push(&scope->objs, o);
    vec_push(&cur_fn->locals, o);
    return o;
}

static void check_local_decl(Node *n) {
    check_var_type(n->decl_ty, n->name, n->loc);
    if (n->storage == ST_EXTERN) {
        Scope *saved = scope;
        scope = global_scope;
        declare_global(n);
        scope = saved;
        if (n->var) vec_push(&scope->objs, n->var);
        return;
    }
    Type *ty = complete_array(n->decl_ty, n->init, n->loc);
    if (n->storage == ST_STATIC) {
        if (find_in(scope, n->name)) error_at(n->loc, "redefinition of '%s'", n->name);
        Obj *g = xalloc(sizeof(Obj));
        g->name = n->name;
        g->ty = ty;
        g->loc = n->loc;
        g->is_global = 1;
        g->is_static = 1;
        g->is_defined = 1;
        g->ir_name = xformat("@%s.%s.%d", cur_fn->name, n->name, ++static_counter);
        if (n->init) g->init = check_init(ty, n->init, 1);
        vec_push(&scope->objs, g);
        vec_push(&program->globals, g);
        n->var = g;
        n->init = NULL; /* initialised statically, not on each entry */
        return;
    }
    /* As in C, the name is already in scope inside its own initializer. */
    Obj *v = new_local(n->name, ty, n->loc);
    n->var = v;
    if (n->init) n->init = check_init(ty, n->init, 0);
}

/* ------------------------------------------------------------------ */
/* Statements                                                          */
/* ------------------------------------------------------------------ */

static void check_stmt(Node *n);

static void check_block_items(Node *blk) {
    for (int i = 0; i < blk->items.len; i++) check_stmt(blk->items.items[i]);
}

static void check_stmt(Node *n) {
    switch (n->kind) {
    case ND_BLOCK:
        enter_scope();
        check_block_items(n);
        leave_scope();
        return;
    case ND_DECL_GROUP:
        for (int i = 0; i < n->items.len; i++) {
            Node *d = n->items.items[i];
            if (d->kind == ND_FUNC) declare_function(d);
            else check_local_decl(d);
        }
        return;
    case ND_EXPR_STMT:
        n->lhs = check_expr(n->lhs);
        if (n->lhs->ty->kind == TY_FUNC) n->lhs = rvalue(n->lhs);
        return;
    case ND_IF:
        n->cond = check_scalar_cond(n->cond);
        check_stmt(n->then);
        if (n->els) check_stmt(n->els);
        return;
    case ND_WHILE:
    case ND_DO:
        n->cond = check_scalar_cond(n->cond);
        check_stmt(n->body);
        return;
    case ND_FOR:
        enter_scope();
        if (n->init) check_stmt(n->init);
        if (n->cond) n->cond = check_scalar_cond(n->cond);
        if (n->inc) n->inc = checked_rvalue(n->inc);
        check_stmt(n->body);
        leave_scope();
        return;
    case ND_RETURN: {
        Type *ret = cur_fn->ty->ret;
        if (n->lhs) {
            Node *e = checked_rvalue(n->lhs);
            if (ret->kind == TY_VOID) {
                if (e->ty->kind != TY_VOID)
                    error_at(n->loc, "void function '%s' should not return a value", cur_fn->name);
                n->lhs = e;
                return;
            }
            n->lhs = assign_convert(e, ret, "returning");
        } else if (ret->kind != TY_VOID) {
            error_at(n->loc, "non-void function '%s' should return a value", cur_fn->name);
        }
        return;
    }
    case ND_BREAK:
    case ND_CONTINUE:
    case ND_NULL_STMT:
        return;
    default:
        error_at(n->loc, "unexpected %s node in statement", node_kind_name(n->kind));
    }
}

static void check_function(Node *n) {
    Obj *fn = n->var;
    cur_fn = fn;
    local_counter = 0;
    Type *ft = fn->ty;
    if (strcmp(fn->name, "main") == 0 && ft->ret->kind != TY_INT)
        error_at(n->loc, "'main' must return 'int'");
    enter_scope();
    fn->nparams = ft->nparams;
    fn->params = xalloc(sizeof(Obj *) * (size_t)(ft->nparams ? ft->nparams : 1));
    for (int i = 0; i < ft->nparams; i++) {
        const char *name = n->param_names[i] ? n->param_names[i] : xformat("__unnamed%d", i);
        fn->params[i] = new_local(name, ft->params[i], n->param_locs[i]);
    }
    /* the outermost block shares the parameters' scope */
    check_block_items(n->body);
    leave_scope();
    cur_fn = NULL;
}

int analyze_program(Program *prog) {
    int errors_before = error_count();
    program = prog;
    scope = NULL;
    enter_scope();
    global_scope = scope;
    static_counter = 0;

    /* Pre-pass: every function signature is visible everywhere. */
    for (int i = 0; i < prog->items.len; i++) {
        Node *n = prog->items.items[i];
        if (n->kind == ND_FUNC) declare_function(n);
    }
    for (int i = 0; i < prog->items.len; i++) {
        Node *n = prog->items.items[i];
        if (n->kind == ND_DECL) declare_global(n);
        else if (n->kind == ND_FUNC && n->body && n->var && n->var->body == n->body) check_function(n);
    }
    return error_count() == errors_before;
}
