#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "../parser/parser.h"
#include "types.h"

/*
 * Semantic analysis:
 *  - resolves every identifier to an Obj (with block scoping);
 *  - computes the type of every expression;
 *  - inserts explicit ND_CAST nodes for implicit conversions (integer
 *    promotions, usual arithmetic conversions, assignment conversions)
 *    and ND_ADDR nodes for array-to-pointer decay;
 *  - lowers a[i] and pointer arithmetic to ND_PTR_ADD / ND_PTR_SUB /
 *    ND_PTR_DIFF, and folds sizeof to a constant;
 *  - checks lvalues, argument counts and types, return statements and
 *    global initializers.
 * Functions are entered in a pre-pass, so they may be called before their
 * definition. Errors are reported via error_at(). Returns 1 on success.
 */
int analyze_program(Program *prog);

#endif
