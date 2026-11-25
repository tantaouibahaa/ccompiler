/*
 * Recursive-descent parser over the token array produced by the tokenizer.
 * Lookahead is just an index into the array, so the parser can peek as far
 * as it likes without any rewinding.
 *
 * Error recovery is panic-mode: a syntax error is reported and control jumps
 * (longjmp) back to the innermost statement or top-level declaration being
 * parsed, which skips ahead to a synchronising token and carries on.
 */
#include "../../include/parser/parser.h"

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    Token *toks;
    int pos;
    int count;
    jmp_buf *recover;
    int loop_depth;
    int eof_reported;
} Parser;

static Parser P;

/* ------------------------------------------------------------------ */
/* Token helpers                                                       */
/* ------------------------------------------------------------------ */

static Token *tok(void) { return &P.toks[P.pos]; }

static Token *peek(int n) {
    int i = P.pos + n;
    return i < P.count ? &P.toks[i] : &P.toks[P.count - 1];
}

static void advance(void) {
    if (P.toks[P.pos].kind != TK_EOF) P.pos++;
}

static int tok_is(Token *t, const char *s) {
    return (t->kind == TK_PUNCT || t->kind == TK_KEYWORD) && strcmp(t->text, s) == 0;
}

static int is(const char *s) { return tok_is(tok(), s); }

static int accept(const char *s) {
    if (is(s)) {
        advance();
        return 1;
    }
    return 0;
}

static const char *describe(Token *t) {
    if (t->kind == TK_EOF) return "end of file";
    return xformat("'%s'", t->text);
}

static _Noreturn void syntax_error_at(Token *t, const char *msg) {
    error_at(t->loc, "%s", msg);
    longjmp(*P.recover, 1);
}

static void expect(const char *s) {
    if (accept(s)) return;
    /* A missing ';' is best reported right after the previous token. */
    Token *t = tok();
    if (strcmp(s, ";") == 0 && P.pos > 0) {
        Token *prev = &P.toks[P.pos - 1];
        SrcLoc loc = prev->loc;
        loc.col += (int)strlen(prev->text);
        error_at(loc, "expected ';' before %s", describe(t));
        longjmp(*P.recover, 1);
    }
    syntax_error_at(t, xformat("expected '%s' before %s", s, describe(t)));
}

static char *expect_ident(const char *what) {
    Token *t = tok();
    if (t->kind != TK_IDENT) syntax_error_at(t, xformat("expected %s before %s", what, describe(t)));
    advance();
    return t->text;
}

Node *new_node(NodeKind kind, SrcLoc loc) {
    Node *n = xalloc(sizeof(Node));
    n->kind = kind;
    n->loc = loc;
    return n;
}

static Node *new_binary(NodeKind kind, Node *lhs, Node *rhs, SrcLoc loc) {
    Node *n = new_node(kind, loc);
    n->lhs = lhs;
    n->rhs = rhs;
    return n;
}

static Node *new_unary(NodeKind kind, Node *lhs, SrcLoc loc) {
    Node *n = new_node(kind, loc);
    n->lhs = lhs;
    return n;
}

/* ------------------------------------------------------------------ */
/* Types and declarators                                               */
/* ------------------------------------------------------------------ */

static const char *type_keywords[] = {
    "void", "char",   "int",    "long",    "short",    "signed",  "unsigned", "const",
    "static", "extern", "struct", "union", "enum",     "typedef", "float",    "double",
    "_Bool", "volatile", "register", "auto", "inline", "restrict",
};

static int is_type_start_tok(Token *t) {
    if (t->kind != TK_KEYWORD) return 0;
    for (size_t i = 0; i < sizeof(type_keywords) / sizeof(type_keywords[0]); i++)
        if (strcmp(t->text, type_keywords[i]) == 0) return 1;
    return 0;
}

static int is_type_start(void) { return is_type_start_tok(tok()); }

static Node *assign_expr(void);
static Node *expr(void);
static Node *cond_expr(void);
static Node *cast_expr(void);
static Node *stmt(void);
static Node *compound_stmt(void);

/* declaration-specifiers: storage class + base type. */
static Type *declspec(int *storage) {
    Token *start = tok();
    int n_void = 0, n_char = 0, n_int = 0, n_long = 0, n_signed = 0;
    if (storage) *storage = ST_NONE;
    for (;;) {
        Token *t = tok();
        if (t->kind != TK_KEYWORD) break;
        const char *k = t->text;
        if (!strcmp(k, "const") || !strcmp(k, "volatile") || !strcmp(k, "register") || !strcmp(k, "auto") ||
            !strcmp(k, "inline") || !strcmp(k, "restrict")) {
            advance();
            continue;
        }
        if (!strcmp(k, "static") || !strcmp(k, "extern")) {
            if (!storage) syntax_error_at(t, xformat("storage class '%s' is not allowed here", k));
            if (*storage != ST_NONE) syntax_error_at(t, "multiple storage classes in declaration");
            *storage = k[0] == 's' ? ST_STATIC : ST_EXTERN;
            advance();
            continue;
        }
        if (!strcmp(k, "void")) n_void++;
        else if (!strcmp(k, "char")) n_char++;
        else if (!strcmp(k, "int")) n_int++;
        else if (!strcmp(k, "long")) n_long++;
        else if (!strcmp(k, "signed")) n_signed++;
        else if (!strcmp(k, "unsigned")) syntax_error_at(t, "unsigned types are not supported");
        else if (!strcmp(k, "short")) syntax_error_at(t, "'short' is not supported");
        else if (!strcmp(k, "struct") || !strcmp(k, "union") || !strcmp(k, "enum") || !strcmp(k, "typedef") ||
                 !strcmp(k, "float") || !strcmp(k, "double") || !strcmp(k, "_Bool"))
            syntax_error_at(t, xformat("'%s' is not supported", k));
        else break;
        advance();
    }
    int total = n_void + n_char + n_int + n_long + n_signed;
    if (total == 0) syntax_error_at(start, xformat("expected type specifier before %s", describe(start)));
    if (n_void) {
        if (total != 1) syntax_error_at(start, "invalid combination of type specifiers");
        return ty_void;
    }
    if (n_char) {
        if (n_char > 1 || n_int || n_long || n_signed > 1)
            syntax_error_at(start, "invalid combination of type specifiers");
        return ty_char;
    }
    if (n_long > 2 || n_int > 1 || n_signed > 1) syntax_error_at(start, "invalid combination of type specifiers");
    return n_long ? ty_long : ty_int;
}

static long long array_dim(void) {
    Token *t = tok();
    Node *e = cond_expr();
    long long v;
    if (!const_eval(e, &v)) syntax_error_at(t, "array size must be an integer constant expression");
    if (v <= 0) syntax_error_at(t, "array size must be positive");
    return v;
}

/* Applies trailing [N][M]... to base; 'allow_unsized' permits a leading []. */
static Type *array_suffix(Type *base, int allow_unsized) {
    long long dims[16];
    int n = 0;
    while (is("[")) {
        Token *lb = tok();
        advance();
        if (n == 16) syntax_error_at(lb, "too many array dimensions");
        if (is("]")) {
            if (n != 0 || !allow_unsized) syntax_error_at(lb, "array has incomplete element type");
            dims[n++] = -1;
        } else {
            dims[n++] = array_dim();
        }
        expect("]");
    }
    for (int i = n - 1; i >= 0; i--) base = array_of(base, (long)dims[i]);
    return base;
}

static Type *pointers(Type *ty) {
    while (accept("*")) {
        ty = pointer_to(ty);
        while (accept("const") || accept("volatile") || accept("restrict")) {
        }
    }
    return ty;
}

typedef struct {
    char *name;
    SrcLoc loc;
    Type *ty;
    char **param_names;
    SrcLoc *param_locs;
} Declarator;

static Type *func_params(Type *ret, Declarator *d) {
    /* '(' already consumed */
    PtrVec types = {0}, names = {0};
    PtrVec locs = {0};
    int variadic = 0, has_proto = 1;
    if (is(")")) {
        has_proto = 0;
    } else if (is("void") && tok_is(peek(1), ")")) {
        advance();
    } else {
        for (;;) {
            if (accept("...")) {
                variadic = 1;
                break;
            }
            Token *pt = tok();
            Type *ty = pointers(declspec(NULL));
            if (is("(")) syntax_error_at(tok(), "function pointer parameters are not supported");
            char *name = NULL;
            SrcLoc loc = pt->loc;
            if (tok()->kind == TK_IDENT) {
                loc = tok()->loc;
                name = tok()->text;
                advance();
            }
            ty = array_suffix(ty, 1);
            if (ty->kind == TY_ARRAY) ty = pointer_to(ty->base); /* parameter adjustment */
            if (ty->kind == TY_VOID) syntax_error_at(pt, "parameter has incomplete type 'void'");
            vec_push(&types, ty);
            vec_push(&names, name);
            SrcLoc *lp = xalloc(sizeof(SrcLoc));
            *lp = loc;
            vec_push(&locs, lp);
            if (!accept(",")) break;
        }
    }
    expect(")");
    int n = types.len;
    Type **params = xalloc(sizeof(Type *) * (size_t)(n ? n : 1));
    d->param_names = xalloc(sizeof(char *) * (size_t)(n ? n : 1));
    d->param_locs = xalloc(sizeof(SrcLoc) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++) {
        params[i] = types.items[i];
        d->param_names[i] = names.items[i];
        d->param_locs[i] = *(SrcLoc *)locs.items[i];
    }
    if (ret->kind == TY_ARRAY) syntax_error_at(tok(), "function cannot return an array");
    return func_type(ret, params, n, variadic, has_proto);
}

static Declarator declarator(Type *base) {
    Declarator d;
    memset(&d, 0, sizeof(d));
    Type *ty = pointers(base);
    if (is("(")) syntax_error_at(tok(), "parenthesized declarators (e.g. function pointers) are not supported");
    d.loc = tok()->loc;
    d.name = expect_ident("identifier");
    if (accept("(")) ty = func_params(ty, &d);
    else ty = array_suffix(ty, 1);
    d.ty = ty;
    return d;
}

/* type-name, as used by casts and sizeof. */
static Type *type_name_(void) {
    Type *ty = pointers(declspec(NULL));
    if (is("(")) syntax_error_at(tok(), "function pointer types are not supported");
    return array_suffix(ty, 0);
}

/* ------------------------------------------------------------------ */
/* Expressions                                                         */
/* ------------------------------------------------------------------ */

static Node *primary(void) {
    Token *t = tok();
    if (accept("(")) {
        Node *n = expr();
        expect(")");
        return n;
    }
    if (t->kind == TK_NUM || t->kind == TK_CHAR) {
        advance();
        Node *n = new_node(ND_NUM, t->loc);
        n->ival = t->ival;
        n->ty = (t->kind == TK_NUM && t->is_long) ? ty_long : ty_int;
        return n;
    }
    if (t->kind == TK_STR) {
        /* adjacent string literals are concatenated */
        StrBuf sb;
        sb_init(&sb);
        int len = 0;
        while (tok()->kind == TK_STR) {
            Token *s = tok();
            for (int i = 0; i < s->str_len; i++) sb_putc(&sb, s->str[i]);
            len += s->str_len;
            advance();
        }
        Node *n = new_node(ND_STR, t->loc);
        n->str = xalloc((size_t)len + 1);
        memcpy(n->str, sb.data, (size_t)len);
        n->str_len = len;
        sb_free(&sb);
        return n;
    }
    if (t->kind == TK_IDENT) {
        advance();
        Node *n = new_node(ND_VAR, t->loc);
        n->name = t->text;
        return n;
    }
    syntax_error_at(t, xformat("expected expression before %s", describe(t)));
}

static Node *postfix(void) {
    Node *n = primary();
    for (;;) {
        Token *t = tok();
        if (accept("[")) {
            Node *idx = expr();
            expect("]");
            n = new_binary(ND_INDEX, n, idx, t->loc);
            continue;
        }
        if (is("(")) {
            if (n->kind != ND_VAR) syntax_error_at(t, "called object is not a function name");
            advance();
            Node *call = new_node(ND_CALL, n->loc);
            call->name = n->name;
            if (!is(")")) {
                do {
                    vec_push(&call->items, assign_expr());
                } while (accept(","));
            }
            expect(")");
            n = call;
            continue;
        }
        if (accept("++")) {
            n = new_unary(ND_POSTINC, n, t->loc);
            continue;
        }
        if (accept("--")) {
            n = new_unary(ND_POSTDEC, n, t->loc);
            continue;
        }
        if (is(".") || is("->")) syntax_error_at(t, "structs and member access are not supported");
        return n;
    }
}

static Node *unary(void) {
    Token *t = tok();
    if (accept("+")) {
        Node *n = new_node(ND_CAST, t->loc); /* unary plus: integer promotion */
        n->lhs = cast_expr();
        n->decl_ty = NULL; /* resolved to the promoted type by semantic analysis */
        return n;
    }
    if (accept("-")) return new_unary(ND_NEG, cast_expr(), t->loc);
    if (accept("!")) return new_unary(ND_NOT, cast_expr(), t->loc);
    if (accept("~")) return new_unary(ND_BITNOT, cast_expr(), t->loc);
    if (accept("*")) return new_unary(ND_DEREF, cast_expr(), t->loc);
    if (accept("&")) return new_unary(ND_ADDR, cast_expr(), t->loc);
    if (accept("++")) return new_unary(ND_PREINC, unary(), t->loc);
    if (accept("--")) return new_unary(ND_PREDEC, unary(), t->loc);
    if (accept("sizeof")) {
        if (is("(") && is_type_start_tok(peek(1))) {
            advance();
            Node *n = new_node(ND_SIZEOF_TYPE, t->loc);
            n->decl_ty = type_name_();
            expect(")");
            return n;
        }
        return new_unary(ND_SIZEOF_EXPR, unary(), t->loc);
    }
    return postfix();
}

static Node *cast_expr(void) {
    if (is("(") && is_type_start_tok(peek(1))) {
        Token *t = tok();
        advance();
        Type *ty = type_name_();
        expect(")");
        if (is("{")) syntax_error_at(tok(), "compound literals are not supported");
        Node *n = new_node(ND_CAST, t->loc);
        n->decl_ty = ty;
        n->lhs = cast_expr();
        return n;
    }
    return unary();
}

typedef struct {
    const char *op;
    NodeKind kind;
} BinOp;

static Node *binary_level(int level);

/* Binary operator precedence table, lowest first. */
static const BinOp levels[][5] = {
    {{"||", ND_LOGOR}},
    {{"&&", ND_LOGAND}},
    {{"|", ND_BITOR}},
    {{"^", ND_BITXOR}},
    {{"&", ND_BITAND}},
    {{"==", ND_EQ}, {"!=", ND_NE}},
    {{"<", ND_LT}, {"<=", ND_LE}, {">", ND_GT}, {">=", ND_GE}},
    {{"<<", ND_SHL}, {">>", ND_SHR}},
    {{"+", ND_ADD}, {"-", ND_SUB}},
    {{"*", ND_MUL}, {"/", ND_DIV}, {"%", ND_MOD}},
};
#define NLEVELS ((int)(sizeof(levels) / sizeof(levels[0])))

static Node *binary_level(int level) {
    if (level == NLEVELS) return cast_expr();
    Node *n = binary_level(level + 1);
    for (;;) {
        Token *t = tok();
        int found = 0;
        for (int i = 0; i < 5 && levels[level][i].op; i++) {
            if (is(levels[level][i].op)) {
                advance();
                n = new_binary(levels[level][i].kind, n, binary_level(level + 1), t->loc);
                found = 1;
                break;
            }
        }
        if (!found) return n;
    }
}

static Node *cond_expr(void) {
    Node *c = binary_level(0);
    Token *t = tok();
    if (!accept("?")) return c;
    Node *n = new_node(ND_COND, t->loc);
    n->cond = c;
    n->then = expr();
    expect(":");
    n->els = cond_expr();
    return n;
}

static const BinOp assign_ops[] = {
    {"+=", ND_ADD}, {"-=", ND_SUB},     {"*=", ND_MUL},    {"/=", ND_DIV},    {"%=", ND_MOD},
    {"<<=", ND_SHL}, {">>=", ND_SHR},   {"&=", ND_BITAND}, {"|=", ND_BITOR}, {"^=", ND_BITXOR},
};

static Node *assign_expr(void) {
    Node *lhs = cond_expr();
    Token *t = tok();
    if (accept("=")) return new_binary(ND_ASSIGN, lhs, assign_expr(), t->loc);
    for (size_t i = 0; i < sizeof(assign_ops) / sizeof(assign_ops[0]); i++) {
        if (accept(assign_ops[i].op)) {
            Node *n = new_binary(ND_ASSIGN_OP, lhs, assign_expr(), t->loc);
            n->op = assign_ops[i].kind;
            return n;
        }
    }
    return lhs;
}

static Node *expr(void) {
    Node *n = assign_expr();
    while (is(",")) {
        Token *t = tok();
        advance();
        n = new_binary(ND_COMMA, n, assign_expr(), t->loc);
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* Constant expressions                                                */
/* ------------------------------------------------------------------ */

int const_eval(Node *n, long long *out) {
    long long a, b;
    switch (n->kind) {
    case ND_NUM:
        *out = n->ival;
        return 1;
    case ND_SIZEOF_TYPE:
        if (n->decl_ty->size < 0 || n->decl_ty->kind == TY_VOID) return 0;
        *out = n->decl_ty->size;
        return 1;
    case ND_CAST:
        if (!const_eval(n->lhs, &a)) return 0;
        if (!n->decl_ty) {
            *out = a;
            return 1;
        }
        if (n->decl_ty->kind == TY_CHAR) *out = (signed char)a;
        else if (n->decl_ty->kind == TY_INT) *out = (int)a;
        else if (n->decl_ty->kind == TY_LONG || n->decl_ty->kind == TY_PTR) *out = a;
        else return 0;
        return 1;
    case ND_NEG:
        if (!const_eval(n->lhs, &a)) return 0;
        *out = (long long)(0ULL - (unsigned long long)a);
        return 1;
    case ND_NOT:
        if (!const_eval(n->lhs, &a)) return 0;
        *out = !a;
        return 1;
    case ND_BITNOT:
        if (!const_eval(n->lhs, &a)) return 0;
        *out = ~a;
        return 1;
    case ND_COND:
        if (!const_eval(n->cond, &a)) return 0;
        return const_eval(a ? n->then : n->els, out);
    case ND_LOGAND:
        if (!const_eval(n->lhs, &a)) return 0;
        if (!a) {
            *out = 0;
            return 1;
        }
        if (!const_eval(n->rhs, &b)) return 0;
        *out = b != 0;
        return 1;
    case ND_LOGOR:
        if (!const_eval(n->lhs, &a)) return 0;
        if (a) {
            *out = 1;
            return 1;
        }
        if (!const_eval(n->rhs, &b)) return 0;
        *out = b != 0;
        return 1;
    default:
        break;
    }
    if (!n->lhs || !n->rhs) return 0;
    switch (n->kind) {
    case ND_ADD: case ND_SUB: case ND_MUL: case ND_DIV: case ND_MOD: case ND_SHL: case ND_SHR:
    case ND_BITAND: case ND_BITOR: case ND_BITXOR: case ND_EQ: case ND_NE: case ND_LT: case ND_LE:
    case ND_GT: case ND_GE:
        break;
    default:
        return 0;
    }
    if (!const_eval(n->lhs, &a) || !const_eval(n->rhs, &b)) return 0;
    unsigned long long ua = (unsigned long long)a, ub = (unsigned long long)b;
    switch (n->kind) {
    case ND_ADD: *out = (long long)(ua + ub); break;
    case ND_SUB: *out = (long long)(ua - ub); break;
    case ND_MUL: *out = (long long)(ua * ub); break;
    case ND_DIV:
    case ND_MOD:
        if (b == 0 || (b == -1 && a == (-9223372036854775807LL - 1))) return 0;
        *out = n->kind == ND_DIV ? a / b : a % b;
        break;
    case ND_SHL:
        if (b < 0 || b > 63) return 0;
        *out = (long long)(ua << b);
        break;
    case ND_SHR:
        if (b < 0 || b > 63) return 0;
        *out = a >> b;
        break;
    case ND_BITAND: *out = a & b; break;
    case ND_BITOR: *out = a | b; break;
    case ND_BITXOR: *out = a ^ b; break;
    case ND_EQ: *out = a == b; break;
    case ND_NE: *out = a != b; break;
    case ND_LT: *out = a < b; break;
    case ND_LE: *out = a <= b; break;
    case ND_GT: *out = a > b; break;
    case ND_GE: *out = a >= b; break;
    default: return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* Declarations and statements                                         */
/* ------------------------------------------------------------------ */

static Node *initializer(void) {
    Token *t = tok();
    if (accept("{")) {
        Node *n = new_node(ND_INIT_LIST, t->loc);
        while (!is("}")) {
            vec_push(&n->items, initializer());
            if (!accept(",")) break;
        }
        expect("}");
        return n;
    }
    return assign_expr();
}

/* Parses the rest of a declaration after its specifiers. Each declarator
 * becomes an ND_DECL (or ND_FUNC for prototypes) pushed onto 'out'. */
static void init_declarators(Type *base, int storage, PtrVec *out, int toplevel) {
    for (;;) {
        Declarator d = declarator(base);
        if (d.ty->kind == TY_FUNC) {
            Node *f = new_node(ND_FUNC, d.loc);
            f->name = d.name;
            f->decl_ty = d.ty;
            f->storage = storage;
            f->param_names = d.param_names;
            f->param_locs = d.param_locs;
            if (is("=")) syntax_error_at(tok(), "function declaration cannot have an initializer");
            vec_push(out, f);
        } else {
            Node *n = new_node(ND_DECL, d.loc);
            n->name = d.name;
            n->decl_ty = d.ty;
            n->storage = storage;
            if (accept("=")) n->init = initializer();
            (void)toplevel;
            vec_push(out, n);
        }
        if (!accept(",")) break;
    }
    expect(";");
}

static Node *declaration(void) {
    Token *t = tok();
    int storage;
    Type *base = declspec(&storage);
    Node *g = new_node(ND_DECL_GROUP, t->loc);
    if (accept(";")) return g; /* e.g. "int;" declares nothing */
    init_declarators(base, storage, &g->items, 0);
    return g;
}

/* Skips tokens after a syntax error inside a block. */
static void sync_stmt(void) {
    int depth = 0;
    for (;;) {
        Token *t = tok();
        if (t->kind == TK_EOF) return;
        if (is("{")) {
            depth++;
        } else if (is("}")) {
            if (depth == 0) return;
            if (--depth == 0) {
                advance();
                return;
            }
        } else if (is(";") && depth == 0) {
            advance();
            return;
        }
        advance();
    }
}

static Node *stmt_in_loop(void) {
    P.loop_depth++;
    Node *n = stmt();
    P.loop_depth--;
    return n;
}

static Node *stmt(void) {
    Token *t = tok();
    if (is("{")) return compound_stmt();
    if (accept(";")) return new_node(ND_NULL_STMT, t->loc);
    if (accept("if")) {
        Node *n = new_node(ND_IF, t->loc);
        expect("(");
        n->cond = expr();
        expect(")");
        n->then = stmt();
        if (accept("else")) n->els = stmt();
        return n;
    }
    if (accept("while")) {
        Node *n = new_node(ND_WHILE, t->loc);
        expect("(");
        n->cond = expr();
        expect(")");
        n->body = stmt_in_loop();
        return n;
    }
    if (accept("do")) {
        Node *n = new_node(ND_DO, t->loc);
        n->body = stmt_in_loop();
        expect("while");
        expect("(");
        n->cond = expr();
        expect(")");
        expect(";");
        return n;
    }
    if (accept("for")) {
        Node *n = new_node(ND_FOR, t->loc);
        expect("(");
        if (is_type_start()) {
            n->init = declaration();
        } else if (!accept(";")) {
            Node *e = new_node(ND_EXPR_STMT, tok()->loc);
            e->lhs = expr();
            n->init = e;
            expect(";");
        }
        if (!is(";")) n->cond = expr();
        expect(";");
        if (!is(")")) n->inc = expr();
        expect(")");
        n->body = stmt_in_loop();
        return n;
    }
    if (accept("return")) {
        Node *n = new_node(ND_RETURN, t->loc);
        if (!is(";")) n->lhs = expr();
        expect(";");
        return n;
    }
    if (accept("break")) {
        if (P.loop_depth == 0) error_at(t->loc, "'break' statement not in loop");
        expect(";");
        return new_node(ND_BREAK, t->loc);
    }
    if (accept("continue")) {
        if (P.loop_depth == 0) error_at(t->loc, "'continue' statement not in loop");
        expect(";");
        return new_node(ND_CONTINUE, t->loc);
    }
    if (is("switch") || is("case") || is("default") || is("goto"))
        syntax_error_at(t, xformat("'%s' is not supported", t->text));
    if (is("else")) syntax_error_at(t, "'else' without a previous 'if'");
    if (is_type_start()) return declaration();
    Node *n = new_node(ND_EXPR_STMT, t->loc);
    n->lhs = expr();
    expect(";");
    return n;
}

static Node *compound_stmt(void) {
    Node *blk = new_node(ND_BLOCK, tok()->loc);
    expect("{");
    jmp_buf *saved = P.recover;
    while (!is("}")) {
        if (tok()->kind == TK_EOF) {
            if (!P.eof_reported) error_at(tok()->loc, "expected '}' at end of input");
            P.eof_reported = 1;
            P.recover = saved;
            longjmp(*P.recover, 1);
        }
        jmp_buf jb;
        P.recover = &jb;
        if (setjmp(jb) == 0) {
            Node *s = stmt();
            vec_push(&blk->items, s);
        } else {
            sync_stmt();
        }
        P.recover = saved;
    }
    advance();
    return blk;
}

/* ------------------------------------------------------------------ */
/* Top level                                                           */
/* ------------------------------------------------------------------ */

static void sync_toplevel(void) {
    int depth = 0;
    for (;;) {
        Token *t = tok();
        if (t->kind == TK_EOF) return;
        if (is("{")) {
            depth++;
        } else if (is("}")) {
            advance();
            if (depth <= 1) {
                accept(";"); /* e.g. after 'struct s { ... };' */
                return;
            }
            depth--;
            continue;
        } else if (is(";") && depth == 0) {
            advance();
            return;
        }
        advance();
    }
}

static void toplevel(Program *prog) {
    int storage;
    Type *base = declspec(&storage);
    if (accept(";")) return;
    /* A function definition is "declspec declarator {" */
    int save = P.pos;
    Declarator d = declarator(base);
    if (d.ty->kind == TY_FUNC && is("{")) {
        Node *f = new_node(ND_FUNC, d.loc);
        f->name = d.name;
        f->decl_ty = d.ty;
        f->storage = storage;
        f->param_names = d.param_names;
        f->param_locs = d.param_locs;
        for (int i = 0; i < d.ty->nparams; i++)
            if (!d.param_names[i]) error_at(d.param_locs[i], "parameter name omitted in function definition");
        P.loop_depth = 0;
        f->body = compound_stmt();
        vec_push(&prog->items, f);
        return;
    }
    P.pos = save; /* re-parse as an ordinary declaration list */
    init_declarators(base, storage, &prog->items, 1);
}

Program *parse_program(TokenArray *toks) {
    Program *prog = xalloc(sizeof(Program));
    P.toks = toks->tokens;
    P.count = toks->count;
    P.pos = 0;
    P.loop_depth = 0;
    while (tok()->kind != TK_EOF) {
        jmp_buf jb;
        P.recover = &jb;
        if (setjmp(jb) == 0) toplevel(prog);
        else sync_toplevel();
    }
    P.recover = NULL;
    return prog;
}

/* ------------------------------------------------------------------ */
/* AST dump                                                            */
/* ------------------------------------------------------------------ */

const char *node_kind_name(NodeKind kind) {
    static const char *names[] = {
        "Num", "Str", "Var", "Call", "Neg", "Not", "BitNot", "Addr", "Deref", "Index", "PreInc", "PreDec",
        "PostInc", "PostDec", "Add", "Sub", "Mul", "Div", "Mod", "Shl", "Shr", "BitAnd", "BitOr", "BitXor",
        "Eq", "Ne", "Lt", "Le", "Gt", "Ge", "LogAnd", "LogOr", "Assign", "AssignOp", "Cond", "Comma",
        "Cast", "SizeofType", "SizeofExpr", "PtrAdd", "PtrSub", "PtrDiff", "InitList", "Block",
        "DeclGroup", "Decl", "ExprStmt", "If", "While", "Do", "For", "Return", "Break", "Continue",
        "NullStmt", "Function",
    };
    if ((int)kind >= 0 && (size_t)kind < sizeof(names) / sizeof(names[0])) return names[kind];
    return "?";
}

static void print_escaped(const char *s, int len) {
    putchar('"');
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') fputs("\\n", stdout);
        else if (c == '\t') fputs("\\t", stdout);
        else if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c < 32 || c >= 127) printf("\\x%02x", c);
        else putchar(c);
    }
    putchar('"');
}

static void dump(Node *n, int depth, const char *label) {
    if (!n) return;
    printf("%*s", depth * 2, "");
    if (label) printf("%s: ", label);
    printf("%s", node_kind_name(n->kind));
    if (n->kind == ND_ASSIGN_OP) printf(" (%s=)", node_kind_name(n->op));
    if (n->name) printf(" '%s'", n->name);
    if (n->kind == ND_NUM) printf(" %lld", n->ival);
    if (n->kind == ND_STR) {
        putchar(' ');
        print_escaped(n->str, n->str_len);
    }
    if ((n->kind == ND_DECL || n->kind == ND_FUNC || n->kind == ND_CAST || n->kind == ND_SIZEOF_TYPE) &&
        n->decl_ty)
        printf(" <%s>", type_name(n->decl_ty));
    if (n->storage == ST_STATIC) printf(" static");
    if (n->storage == ST_EXTERN) printf(" extern");
    if (n->ty && n->kind != ND_DECL && n->kind != ND_FUNC) printf(" : %s", type_name(n->ty));
    printf("  @%d:%d\n", n->loc.line, n->loc.col);
    if (n->kind == ND_FUNC && n->decl_ty) {
        for (int i = 0; i < n->decl_ty->nparams; i++)
            printf("%*sparam '%s' <%s>\n", depth * 2 + 2, "", n->param_names[i] ? n->param_names[i] : "",
                   type_name(n->decl_ty->params[i]));
    }
    dump(n->cond, depth + 1, "cond");
    dump(n->init, depth + 1, "init");
    dump(n->lhs, depth + 1, NULL);
    dump(n->rhs, depth + 1, NULL);
    dump(n->then, depth + 1, "then");
    dump(n->els, depth + 1, "else");
    dump(n->inc, depth + 1, "inc");
    dump(n->body, depth + 1, "body");
    for (int i = 0; i < n->items.len; i++) dump(n->items.items[i], depth + 1, NULL);
}

void print_ast(Program *prog) {
    printf("Program\n");
    for (int i = 0; i < prog->items.len; i++) dump(prog->items.items[i], 1, NULL);
}
