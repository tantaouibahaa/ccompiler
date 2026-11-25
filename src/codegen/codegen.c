/*
 * LLVM IR generation.
 *
 * Conventions:
 *   - every local variable and parameter lives in an alloca emitted in the
 *     entry block (mem2reg/SROA turn them into SSA values when optimising);
 *   - expression values are i8/i32/i64/ptr matching the C type; conditions
 *     are computed as i1 directly when possible (gen_cond);
 *   - names: temporaries %tN, parameters %.pN, locals %name.N, labels
 *     LN.what, string constants @.str.N - none of these can collide;
 *   - a block that has been terminated (ret/br) is never appended to: any
 *     further code goes into a fresh (unreachable) block.
 */
#include "../../include/codegen/codegen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static StrBuf *out;      /* current function body */
static StrBuf consts;    /* string literal globals */
static int tmp_id;
static int label_id;
static int str_id;
static int terminated;
static const char *cur_label;
static Obj *cur_fn;

#define MAX_LOOP_DEPTH 256
static const char *break_stack[MAX_LOOP_DEPTH];
static const char *continue_stack[MAX_LOOP_DEPTH];
static int loop_depth;

/* ------------------------------------------------------------------ */
/* Emission helpers                                                    */
/* ------------------------------------------------------------------ */

static const char *new_tmp(void) { return xformat("%%t%d", ++tmp_id); }

static const char *new_label(const char *what) { return xformat("L%d.%s", ++label_id, what); }

static void place_label(const char *label) {
    sb_printf(out, "%s:\n", label);
    terminated = 0;
    cur_label = label;
}

static void emit(const char *fmt, ...) {
    if (terminated) place_label(new_label("dead"));
    va_list ap;
    va_start(ap, fmt);
    sb_puts(out, "  ");
    sb_vprintf(out, fmt, ap);
    sb_putc(out, '\n');
    va_end(ap);
}

/* Emits a terminator (br/ret); the current block is then closed. */
static void emit_term(const char *fmt, ...) {
    if (terminated) place_label(new_label("dead"));
    va_list ap;
    va_start(ap, fmt);
    sb_puts(out, "  ");
    sb_vprintf(out, fmt, ap);
    sb_putc(out, '\n');
    va_end(ap);
    terminated = 1;
}

/* Starts a new block, falling through from the current one if it is open. */
static void emit_label(const char *label) {
    if (!terminated) emit_term("br label %%%s", label);
    place_label(label);
}

static const char *llty(Type *t) {
    switch (t->kind) {
    case TY_VOID: return "void";
    case TY_CHAR: return "i8";
    case TY_INT: return "i32";
    case TY_LONG: return "i64";
    case TY_PTR: return "ptr";
    case TY_ARRAY: return xformat("[%ld x %s]", t->array_len, llty(t->base));
    case TY_FUNC: break;
    }
    fatal("internal error: no LLVM type for '%s'", type_name(t));
}

static int bits(Type *t) {
    switch (t->kind) {
    case TY_CHAR: return 8;
    case TY_INT: return 32;
    case TY_LONG: return 64;
    default: return 64;
    }
}

static const char *zero_of(Type *t) {
    if (t->kind == TY_PTR) return "null";
    if (t->kind == TY_ARRAY) return "zeroinitializer";
    return "0";
}

static void escape_bytes(StrBuf *sb, const char *s, int len, long total) {
    sb_puts(sb, "c\"");
    for (long i = 0; i < total; i++) {
        unsigned char c = i < len ? (unsigned char)s[i] : 0;
        if (c >= 32 && c < 127 && c != '"' && c != '\\') sb_putc(sb, (char)c);
        else sb_printf(sb, "\\%02X", c);
    }
    sb_putc(sb, '"');
}

static const char *string_global(Node *n) {
    const char *name = xformat("@.str.%d", str_id++);
    sb_printf(&consts, "%s = private unnamed_addr constant [%d x i8] ", name, n->str_len + 1);
    escape_bytes(&consts, n->str, n->str_len, n->str_len + 1);
    sb_puts(&consts, ", align 1\n");
    return name;
}

/* ------------------------------------------------------------------ */
/* Expressions                                                         */
/* ------------------------------------------------------------------ */

static const char *gen_expr(Node *n);
static const char *gen_cond(Node *n);

static const char *convert(const char *v, Type *from, Type *to) {
    if (to->kind == TY_VOID) return NULL;
    if (from->kind == TY_ARRAY) fatal("internal error: array value not decayed");
    const char *a = llty(from), *b = llty(to);
    if (strcmp(a, b) == 0) return v;
    const char *t = new_tmp();
    if (is_integer(from) && is_integer(to)) {
        emit("%s = %s %s %s to %s", t, bits(from) < bits(to) ? "sext" : "trunc", a, v, b);
    } else if (is_pointer(from) && is_integer(to)) {
        emit("%s = ptrtoint ptr %s to %s", t, v, b);
    } else if (is_integer(from) && is_pointer(to)) {
        if (strcmp(v, "0") == 0) return "null";
        emit("%s = inttoptr %s %s to ptr", t, a, v);
    } else {
        fatal("internal error: cannot convert '%s' to '%s'", type_name(from), type_name(to));
    }
    return t;
}

static const char *gen_addr(Node *n) {
    switch (n->kind) {
    case ND_VAR:
        return n->var->ir_name;
    case ND_DEREF:
        return gen_expr(n->lhs);
    case ND_STR:
        return string_global(n);
    default:
        fatal("internal error: not an lvalue (%s)", node_kind_name(n->kind));
    }
}

static const char *load(Type *ty, const char *addr) {
    const char *t = new_tmp();
    emit("%s = load %s, ptr %s", t, llty(ty), addr);
    return t;
}

static void store(Type *ty, const char *val, const char *addr) {
    emit("store %s %s, ptr %s", llty(ty), val, addr);
}

static const char *gep(Type *elem, const char *ptr, const char *idx) {
    const char *t = new_tmp();
    emit("%s = getelementptr %s, ptr %s, i64 %s", t, llty(elem), ptr, idx);
    return t;
}

static const char *zext_i1(const char *c) {
    const char *t = new_tmp();
    emit("%s = zext i1 %s to i32", t, c);
    return t;
}

static const char *arith_op(NodeKind k) {
    switch (k) {
    case ND_ADD: return "add";
    case ND_SUB: return "sub";
    case ND_MUL: return "mul";
    case ND_DIV: return "sdiv";
    case ND_MOD: return "srem";
    case ND_SHL: return "shl";
    case ND_SHR: return "ashr";
    case ND_BITAND: return "and";
    case ND_BITOR: return "or";
    case ND_BITXOR: return "xor";
    default: fatal("internal error: not an arithmetic operator");
    }
}

static int is_compare(NodeKind k) {
    return k == ND_EQ || k == ND_NE || k == ND_LT || k == ND_LE || k == ND_GT || k == ND_GE;
}

static const char *gen_compare(Node *n) {
    const char *l = gen_expr(n->lhs);
    const char *r = gen_expr(n->rhs);
    Type *t = n->lhs->ty;
    int ptr = is_pointer(t);
    const char *pred;
    switch (n->kind) {
    case ND_EQ: pred = "eq"; break;
    case ND_NE: pred = "ne"; break;
    case ND_LT: pred = ptr ? "ult" : "slt"; break;
    case ND_LE: pred = ptr ? "ule" : "sle"; break;
    case ND_GT: pred = ptr ? "ugt" : "sgt"; break;
    default: pred = ptr ? "uge" : "sge"; break;
    }
    const char *c = new_tmp();
    emit("%s = icmp %s %s %s, %s", c, pred, llty(t), l, r);
    return c;
}

/* && and || with short-circuit evaluation; yields an i1. */
static const char *gen_logical(Node *n) {
    int is_and = n->kind == ND_LOGAND;
    const char *rhs_label = new_label(is_and ? "and.rhs" : "or.rhs");
    const char *end_label = new_label(is_and ? "and.end" : "or.end");
    const char *l = gen_cond(n->lhs);
    const char *lhs_end = cur_label;
    if (is_and) emit_term("br i1 %s, label %%%s, label %%%s", l, rhs_label, end_label);
    else emit_term("br i1 %s, label %%%s, label %%%s", l, end_label, rhs_label);
    place_label(rhs_label);
    const char *r = gen_cond(n->rhs);
    const char *rhs_end = cur_label;
    emit_label(end_label);
    const char *t = new_tmp();
    emit("%s = phi i1 [ %s, %%%s ], [ %s, %%%s ]", t, is_and ? "false" : "true", lhs_end, r, rhs_end);
    return t;
}

/* Evaluates a scalar expression as a branch condition (i1). */
static const char *gen_cond(Node *n) {
    if (is_compare(n->kind)) return gen_compare(n);
    if (n->kind == ND_LOGAND || n->kind == ND_LOGOR) return gen_logical(n);
    if (n->kind == ND_NOT) {
        const char *c = gen_cond(n->lhs);
        const char *t = new_tmp();
        emit("%s = xor i1 %s, true", t, c);
        return t;
    }
    if (n->kind == ND_NUM) return n->ival ? "true" : "false";
    const char *v = gen_expr(n);
    const char *t = new_tmp();
    emit("%s = icmp ne %s %s, %s", t, llty(n->ty), v, zero_of(n->ty));
    return t;
}

static const char *gen_call(Node *n) {
    Obj *fn = n->var;
    Type *ft = fn->ty;
    int nargs = n->items.len;
    const char **vals = xalloc(sizeof(char *) * (size_t)(nargs ? nargs : 1));
    for (int i = 0; i < nargs; i++) vals[i] = gen_expr(n->items.items[i]);
    StrBuf args;
    sb_init(&args);
    for (int i = 0; i < nargs; i++) {
        Node *a = n->items.items[i];
        sb_printf(&args, "%s%s %s", i ? ", " : "", llty(a->ty), vals[i]);
    }
    StrBuf callee_ty;
    sb_init(&callee_ty);
    if (ft->variadic || !ft->has_proto) {
        /* variadic calls must spell out the callee's function type */
        sb_printf(&callee_ty, "%s (", llty(ft->ret));
        for (int i = 0; i < ft->nparams; i++) sb_printf(&callee_ty, "%s%s", i ? ", " : "", llty(ft->params[i]));
        sb_printf(&callee_ty, "%s...) ", ft->nparams ? ", " : "");
    } else {
        sb_printf(&callee_ty, "%s ", llty(ft->ret));
    }
    const char *result = NULL;
    if (ft->ret->kind == TY_VOID) {
        emit("call %s%s(%s)", callee_ty.data, fn->ir_name, args.data);
    } else {
        result = new_tmp();
        emit("%s = call %s%s(%s)", result, callee_ty.data, fn->ir_name, args.data);
    }
    sb_free(&args);
    sb_free(&callee_ty);
    return result;
}

/* ++/-- and compound assignment share this: computes old op rhs. */
static const char *apply_op(NodeKind op, Type *ty, const char *a, const char *b) {
    if (is_pointer(ty)) {
        if (op == ND_SUB) {
            const char *neg = new_tmp();
            emit("%s = sub i64 0, %s", neg, b);
            b = neg;
        }
        return gep(ty->base, a, b);
    }
    const char *t = new_tmp();
    emit("%s = %s %s %s, %s", t, arith_op(op), llty(ty), a, b);
    return t;
}

static const char *gen_cond_expr(Node *n) {
    const char *then_label = new_label("cond.then");
    const char *else_label = new_label("cond.else");
    const char *end_label = new_label("cond.end");
    const char *c = gen_cond(n->cond);
    emit_term("br i1 %s, label %%%s, label %%%s", c, then_label, else_label);
    place_label(then_label);
    const char *a = gen_expr(n->then);
    const char *a_end = cur_label;
    emit_term("br label %%%s", end_label);
    place_label(else_label);
    const char *b = gen_expr(n->els);
    const char *b_end = cur_label;
    emit_term("br label %%%s", end_label);
    place_label(end_label);
    if (n->ty->kind == TY_VOID) return NULL;
    const char *t = new_tmp();
    emit("%s = phi %s [ %s, %%%s ], [ %s, %%%s ]", t, llty(n->ty), a, a_end, b, b_end);
    return t;
}

static const char *gen_expr(Node *n) {
    switch (n->kind) {
    case ND_NUM:
        if (is_pointer(n->ty)) return n->ival ? xformat("inttoptr (i64 %lld to ptr)", n->ival) : "null";
        return xformat("%lld", n->ival);
    case ND_VAR:
    case ND_DEREF:
        if (n->ty->kind == TY_ARRAY) return gen_addr(n);
        return load(n->ty, gen_addr(n));
    case ND_ADDR:
        return gen_addr(n->lhs);
    case ND_CALL:
        return gen_call(n);
    case ND_CAST: {
        const char *v = gen_expr(n->lhs);
        if (n->ty->kind == TY_VOID) return NULL;
        return convert(v, n->lhs->ty, n->ty);
    }
    case ND_NEG: {
        const char *v = gen_expr(n->lhs);
        const char *t = new_tmp();
        emit("%s = sub %s 0, %s", t, llty(n->ty), v);
        return t;
    }
    case ND_BITNOT: {
        const char *v = gen_expr(n->lhs);
        const char *t = new_tmp();
        emit("%s = xor %s %s, -1", t, llty(n->ty), v);
        return t;
    }
    case ND_NOT:
    case ND_EQ: case ND_NE: case ND_LT: case ND_LE: case ND_GT: case ND_GE:
    case ND_LOGAND: case ND_LOGOR:
        return zext_i1(gen_cond(n));
    case ND_ADD: case ND_SUB: case ND_MUL: case ND_DIV: case ND_MOD: case ND_SHL: case ND_SHR:
    case ND_BITAND: case ND_BITOR: case ND_BITXOR: {
        const char *l = gen_expr(n->lhs);
        const char *r = gen_expr(n->rhs);
        const char *t = new_tmp();
        emit("%s = %s %s %s, %s", t, arith_op(n->kind), llty(n->ty), l, r);
        return t;
    }
    case ND_PTR_ADD:
    case ND_PTR_SUB: {
        const char *p = gen_expr(n->lhs);
        const char *i = gen_expr(n->rhs);
        return apply_op(n->kind == ND_PTR_ADD ? ND_ADD : ND_SUB, n->ty, p, i);
    }
    case ND_PTR_DIFF: {
        const char *a = gen_expr(n->lhs);
        const char *b = gen_expr(n->rhs);
        const char *ai = new_tmp(), *bi = new_tmp(), *d = new_tmp();
        emit("%s = ptrtoint ptr %s to i64", ai, a);
        emit("%s = ptrtoint ptr %s to i64", bi, b);
        emit("%s = sub i64 %s, %s", d, ai, bi);
        long size = n->lhs->ty->base->size;
        if (size <= 1) return d;
        const char *q = new_tmp();
        emit("%s = sdiv exact i64 %s, %ld", q, d, size);
        return q;
    }
    case ND_ASSIGN: {
        /* like clang, evaluate the right-hand side first */
        const char *v = gen_expr(n->rhs);
        const char *addr = gen_addr(n->lhs);
        store(n->ty, v, addr);
        return v;
    }
    case ND_ASSIGN_OP: {
        const char *r = gen_expr(n->rhs);
        const char *addr = gen_addr(n->lhs);
        Type *lt = n->lhs->ty;
        const char *old = load(lt, addr);
        const char *res;
        if (is_pointer(lt)) {
            res = apply_op(n->op, lt, old, r);
        } else {
            const char *a = convert(old, lt, n->op_ty);
            res = convert(apply_op(n->op, n->op_ty, a, r), n->op_ty, lt);
        }
        store(lt, res, addr);
        return res;
    }
    case ND_PREINC: case ND_PREDEC: case ND_POSTINC: case ND_POSTDEC: {
        Type *t = n->lhs->ty;
        const char *addr = gen_addr(n->lhs);
        const char *old = load(t, addr);
        int inc = n->kind == ND_PREINC || n->kind == ND_POSTINC;
        const char *res;
        if (is_pointer(t)) {
            res = apply_op(inc ? ND_ADD : ND_SUB, t, old, "1");
        } else {
            res = new_tmp();
            emit("%s = %s %s %s, 1", res, inc ? "add" : "sub", llty(t), old);
        }
        store(t, res, addr);
        return (n->kind == ND_PREINC || n->kind == ND_PREDEC) ? res : old;
    }
    case ND_COND:
        return gen_cond_expr(n);
    case ND_COMMA:
        gen_expr(n->lhs);
        return gen_expr(n->rhs);
    default:
        fatal("internal error: cannot generate %s", node_kind_name(n->kind));
    }
}

/* ------------------------------------------------------------------ */
/* Statements                                                          */
/* ------------------------------------------------------------------ */

static void gen_local_init(const char *addr, Type *ty, Node *init) {
    if (ty->kind == TY_ARRAY) {
        if (init->kind == ND_STR) {
            StrBuf sb;
            sb_init(&sb);
            escape_bytes(&sb, init->str, init->str_len, ty->array_len);
            emit("store %s %s, ptr %s", llty(ty), sb.data, addr);
            sb_free(&sb);
            return;
        }
        emit("store %s zeroinitializer, ptr %s", llty(ty), addr);
        for (int i = 0; i < init->items.len; i++) {
            const char *elem = new_tmp();
            emit("%s = getelementptr %s, ptr %s, i64 0, i64 %d", elem, llty(ty), addr, i);
            gen_local_init(elem, ty->base, init->items.items[i]);
        }
        return;
    }
    store(ty, gen_expr(init), addr);
}

static void gen_stmt(Node *n) {
    switch (n->kind) {
    case ND_BLOCK:
        for (int i = 0; i < n->items.len; i++) gen_stmt(n->items.items[i]);
        return;
    case ND_DECL_GROUP:
        for (int i = 0; i < n->items.len; i++) {
            Node *d = n->items.items[i];
            if (d->kind == ND_DECL && d->init && d->var && !d->var->is_global)
                gen_local_init(d->var->ir_name, d->var->ty, d->init);
        }
        return;
    case ND_EXPR_STMT:
        gen_expr(n->lhs);
        return;
    case ND_NULL_STMT:
        return;
    case ND_IF: {
        const char *then_label = new_label("if.then");
        const char *else_label = n->els ? new_label("if.else") : NULL;
        const char *end_label = new_label("if.end");
        const char *c = gen_cond(n->cond);
        emit_term("br i1 %s, label %%%s, label %%%s", c, then_label, else_label ? else_label : end_label);
        place_label(then_label);
        gen_stmt(n->then);
        if (n->els) {
            if (!terminated) emit_term("br label %%%s", end_label);
            place_label(else_label);
            gen_stmt(n->els);
        }
        emit_label(end_label);
        return;
    }
    case ND_WHILE: {
        const char *cond_label = new_label("while.cond");
        const char *body_label = new_label("while.body");
        const char *end_label = new_label("while.end");
        emit_label(cond_label);
        const char *c = gen_cond(n->cond);
        emit_term("br i1 %s, label %%%s, label %%%s", c, body_label, end_label);
        place_label(body_label);
        break_stack[loop_depth] = end_label;
        continue_stack[loop_depth++] = cond_label;
        gen_stmt(n->body);
        loop_depth--;
        emit_term("br label %%%s", cond_label);
        place_label(end_label);
        return;
    }
    case ND_DO: {
        const char *body_label = new_label("do.body");
        const char *cond_label = new_label("do.cond");
        const char *end_label = new_label("do.end");
        emit_label(body_label);
        break_stack[loop_depth] = end_label;
        continue_stack[loop_depth++] = cond_label;
        gen_stmt(n->body);
        loop_depth--;
        emit_label(cond_label);
        const char *c = gen_cond(n->cond);
        emit_term("br i1 %s, label %%%s, label %%%s", c, body_label, end_label);
        place_label(end_label);
        return;
    }
    case ND_FOR: {
        const char *cond_label = new_label("for.cond");
        const char *body_label = new_label("for.body");
        const char *inc_label = new_label("for.inc");
        const char *end_label = new_label("for.end");
        if (n->init) gen_stmt(n->init);
        emit_label(cond_label);
        if (n->cond) {
            const char *c = gen_cond(n->cond);
            emit_term("br i1 %s, label %%%s, label %%%s", c, body_label, end_label);
        } else {
            emit_term("br label %%%s", body_label);
        }
        place_label(body_label);
        break_stack[loop_depth] = end_label;
        continue_stack[loop_depth++] = inc_label;
        gen_stmt(n->body);
        loop_depth--;
        emit_label(inc_label);
        if (n->inc) gen_expr(n->inc);
        emit_term("br label %%%s", cond_label);
        place_label(end_label);
        return;
    }
    case ND_RETURN: {
        Type *ret = cur_fn->ty->ret;
        if (n->lhs) {
            const char *v = gen_expr(n->lhs);
            if (ret->kind == TY_VOID) {
                emit_term("ret void");
                return;
            }
            emit_term("ret %s %s", llty(ret), v);
        } else {
            emit_term("ret void");
        }
        return;
    }
    case ND_BREAK:
        emit_term("br label %%%s", break_stack[loop_depth - 1]);
        return;
    case ND_CONTINUE:
        emit_term("br label %%%s", continue_stack[loop_depth - 1]);
        return;
    default:
        fatal("internal error: cannot generate statement %s", node_kind_name(n->kind));
    }
}

/* ------------------------------------------------------------------ */
/* Functions and globals                                               */
/* ------------------------------------------------------------------ */

static void gen_function(StrBuf *module, Obj *fn) {
    StrBuf body;
    sb_init(&body);
    out = &body;
    cur_fn = fn;
    tmp_id = 0;
    label_id = 0;
    loop_depth = 0;
    terminated = 0;
    Type *ft = fn->ty;

    sb_printf(module, "define %s%s %s(", fn->is_static ? "internal " : "", llty(ft->ret), fn->ir_name);
    for (int i = 0; i < fn->nparams; i++)
        sb_printf(module, "%s%s %%.p%d", i ? ", " : "", llty(fn->params[i]->ty), i);
    sb_puts(module, ") {\n");

    place_label("entry");
    for (int i = 0; i < fn->locals.len; i++) {
        Obj *v = fn->locals.items[i];
        emit("%s = alloca %s, align %d", v->ir_name, llty(v->ty), v->ty->align);
    }
    for (int i = 0; i < fn->nparams; i++) store(fn->params[i]->ty, xformat("%%.p%d", i), fn->params[i]->ir_name);

    gen_stmt(fn->body);

    if (!terminated) {
        if (ft->ret->kind == TY_VOID) emit_term("ret void");
        else emit_term("ret %s %s", llty(ft->ret), zero_of(ft->ret)); /* main returns 0 */
    }
    sb_puts(module, body.data);
    sb_puts(module, "}\n\n");
    sb_free(&body);
    out = NULL;
}

static void const_init(StrBuf *sb, Type *ty, Node *init) {
    if (!init) {
        sb_puts(sb, zero_of(ty));
        return;
    }
    if (ty->kind == TY_ARRAY) {
        if (init->kind == ND_STR) {
            escape_bytes(sb, init->str, init->str_len, ty->array_len);
            return;
        }
        sb_putc(sb, '[');
        for (long i = 0; i < ty->array_len; i++) {
            sb_printf(sb, "%s%s ", i ? ", " : "", llty(ty->base));
            const_init(sb, ty->base, i < init->items.len ? init->items.items[i] : NULL);
        }
        sb_putc(sb, ']');
        return;
    }
    if (init->kind == ND_STR) {
        sb_puts(sb, string_global(init));
        return;
    }
    long long v = init->ival;
    if (ty->kind == TY_PTR) {
        sb_puts(sb, v ? xformat("inttoptr (i64 %lld to ptr)", v) : "null");
        return;
    }
    if (ty->kind == TY_CHAR) v = (signed char)v;
    else if (ty->kind == TY_INT) v = (int)v;
    sb_printf(sb, "%lld", v);
}

static void gen_global(StrBuf *sb, Obj *g) {
    if (!g->is_defined) {
        if (g->is_used) sb_printf(sb, "%s = external global %s\n", g->ir_name, llty(g->ty));
        return;
    }
    sb_printf(sb, "%s = %sglobal %s ", g->ir_name, g->is_static ? "internal " : "", llty(g->ty));
    const_init(sb, g->ty, g->init);
    sb_printf(sb, ", align %d\n", g->ty->align);
}

static void gen_declaration(StrBuf *sb, Obj *fn) {
    Type *ft = fn->ty;
    sb_printf(sb, "declare %s %s(", llty(ft->ret), fn->ir_name);
    for (int i = 0; i < ft->nparams; i++) sb_printf(sb, "%s%s", i ? ", " : "", llty(ft->params[i]));
    if (ft->variadic || !ft->has_proto) sb_puts(sb, ft->nparams ? ", ..." : "...");
    sb_puts(sb, ")\n");
}

char *generate_ir(Program *prog, const CodegenOptions *opts) {
    StrBuf module, globals, funcs;
    sb_init(&module);
    sb_init(&globals);
    sb_init(&funcs);
    sb_init(&consts);
    str_id = 0;

    const char *src = opts && opts->source_name ? opts->source_name : "<stdin>";
    sb_printf(&module, "; ModuleID = '%s'\nsource_filename = \"%s\"\n", src, src);
    if (opts && opts->target_triple) sb_printf(&module, "target triple = \"%s\"\n", opts->target_triple);
    sb_putc(&module, '\n');

    for (int i = 0; i < prog->globals.len; i++) gen_global(&globals, prog->globals.items[i]);
    for (int i = 0; i < prog->functions.len; i++) {
        Obj *fn = prog->functions.items[i];
        if (fn->is_defined) gen_function(&funcs, fn);
    }

    sb_puts(&module, globals.data);
    sb_puts(&module, consts.data);
    if (globals.len || consts.len) sb_putc(&module, '\n');
    sb_puts(&module, funcs.data);
    for (int i = 0; i < prog->functions.len; i++) {
        Obj *fn = prog->functions.items[i];
        if (!fn->is_defined && fn->is_used) gen_declaration(&module, fn);
    }

    sb_free(&globals);
    sb_free(&funcs);
    sb_free(&consts);
    return module.data; /* ownership passes to the caller */
}
