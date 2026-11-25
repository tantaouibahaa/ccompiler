#ifndef PARSER_H
#define PARSER_H

#include "../common/common.h"
#include "../semantic/types.h"
#include "../tokenizer/tokenizer.h"

typedef enum {
    /* ---- expressions ---- */
    ND_NUM,        /* integer / character constant: ival */
    ND_STR,        /* string literal: str, str_len */
    ND_VAR,        /* identifier: name (-> var after analysis) */
    ND_CALL,       /* name(items...) */
    ND_NEG,        /* -lhs */
    ND_NOT,        /* !lhs */
    ND_BITNOT,     /* ~lhs */
    ND_ADDR,       /* &lhs (also inserted for array-to-pointer decay) */
    ND_DEREF,      /* *lhs */
    ND_INDEX,      /* lhs[rhs] (lowered to *(lhs + rhs) by semantic analysis) */
    ND_PREINC,
    ND_PREDEC,
    ND_POSTINC,
    ND_POSTDEC,
    ND_ADD,
    ND_SUB,
    ND_MUL,
    ND_DIV,
    ND_MOD,
    ND_SHL,
    ND_SHR,
    ND_BITAND,
    ND_BITOR,
    ND_BITXOR,
    ND_EQ,
    ND_NE,
    ND_LT,
    ND_LE,
    ND_GT,
    ND_GE,
    ND_LOGAND,
    ND_LOGOR,
    ND_ASSIGN,     /* lhs = rhs */
    ND_ASSIGN_OP,  /* lhs op= rhs (op holds the operator kind) */
    ND_COND,       /* cond ? then : els */
    ND_COMMA,      /* lhs, rhs */
    ND_CAST,       /* (decl_ty) lhs; also inserted for implicit conversions */
    ND_SIZEOF_TYPE,/* sizeof(decl_ty) */
    ND_SIZEOF_EXPR,/* sizeof lhs */
    ND_PTR_ADD,    /* pointer lhs + integer rhs (from semantic analysis) */
    ND_PTR_SUB,    /* pointer lhs - integer rhs */
    ND_PTR_DIFF,   /* pointer lhs - pointer rhs */
    ND_INIT_LIST,  /* { items... } */
    /* ---- statements ---- */
    ND_BLOCK,      /* { items... } */
    ND_DECL_GROUP, /* int a = 1, b; -> items are ND_DECL */
    ND_DECL,       /* one declarator: name, decl_ty, init, storage */
    ND_EXPR_STMT,
    ND_IF,
    ND_WHILE,
    ND_DO,
    ND_FOR,        /* init (stmt), cond, inc, body */
    ND_RETURN,
    ND_BREAK,
    ND_CONTINUE,
    ND_NULL_STMT,
    /* ---- top level ---- */
    ND_FUNC        /* function definition (body != NULL) or prototype */
} NodeKind;

enum { ST_NONE, ST_STATIC, ST_EXTERN };

typedef struct Node Node;
typedef struct Obj Obj;

/* A named entity: variable, parameter or function. Created by semantic analysis. */
struct Obj {
    char *name;
    Type *ty;
    SrcLoc loc;
    int is_global;     /* global or static-local storage */
    int is_function;
    int is_defined;    /* function has a body / global has a definition */
    int is_static;     /* internal linkage */
    int is_used;
    char *ir_name;     /* "@name", "%name.3", ... */
    Node *init;        /* globals: checked initializer */
    /* functions */
    Obj **params;
    int nparams;
    PtrVec locals;     /* every local (incl. params) needing an alloca */
    Node *body;
};

struct Node {
    NodeKind kind;
    SrcLoc loc;
    Type *ty;          /* expression type, filled by semantic analysis */

    Node *lhs;
    Node *rhs;
    Node *cond;
    Node *then;
    Node *els;
    Node *init;        /* for-init statement / declaration initializer */
    Node *inc;
    Node *body;

    NodeKind op;       /* ND_ASSIGN_OP: the arithmetic operator */
    Type *op_ty;       /* ND_ASSIGN_OP: type the operation is computed in */

    PtrVec items;      /* block statements, call args, init list, decl group */

    char *name;
    long long ival;
    char *str;
    int str_len;

    Type *decl_ty;     /* declared / cast / sizeof type */
    int storage;       /* ST_* for declarations and functions */
    char **param_names;
    SrcLoc *param_locs;

    Obj *var;          /* resolved symbol */
    int poisoned;      /* an error was already reported for this expression */
};

typedef struct {
    PtrVec items;      /* ND_FUNC and ND_DECL nodes in source order */
    /* filled by semantic analysis */
    PtrVec globals;    /* Obj*: global variables (incl. static locals) */
    PtrVec functions;  /* Obj*: all functions */
} Program;

/* Parses a token array. Syntax errors are reported via error_at(); the
 * parser recovers and continues, so check error_count() afterwards. */
Program *parse_program(TokenArray *toks);

/* Evaluates an integer constant expression. Returns 1 on success. */
int const_eval(Node *n, long long *out);

Node *new_node(NodeKind kind, SrcLoc loc);
const char *node_kind_name(NodeKind kind);
void print_ast(Program *prog);

#endif
