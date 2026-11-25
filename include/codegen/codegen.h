#ifndef CODEGEN_H
#define CODEGEN_H

#include "../parser/parser.h"

typedef struct {
    const char *source_name;   /* recorded as source_filename */
    const char *target_triple; /* optional; NULL lets clang pick its default */
} CodegenOptions;

/*
 * Lowers an analysed program to textual LLVM IR (opaque-pointer dialect,
 * LLVM 15+). The returned string is malloc'ed; the caller frees it.
 */
char *generate_ir(Program *prog, const CodegenOptions *opts);

#endif
