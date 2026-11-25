/*
 * ccompiler driver: source -> tokens -> AST -> analysed AST -> LLVM IR,
 * then (unless -S) clang turns the IR into a native executable.
 */
#include "../include/codegen/codegen.h"
#include "../include/common/common.h"
#include "../include/parser/parser.h"
#include "../include/semantic/semantic.h"
#include "../include/tokenizer/tokenizer.h"

#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

#define CCOMPILER_VERSION "1.0.0"

static void usage(FILE *f) {
    fputs("usage: ccompiler [options] <file.c>\n"
          "\n"
          "options:\n"
          "  -o <path>          write output to <path> (default: a.out, or <file>.ll with -S;\n"
          "                     '-' writes IR to stdout)\n"
          "  -S                 emit LLVM IR instead of linking an executable\n"
          "  -O0 .. -O3         optimisation level passed to clang when linking (default -O0)\n"
          "  --target <triple>  set the module's target triple (also passed to clang)\n"
          "  --emit-tokens      print the token stream and exit\n"
          "  --emit-ast         print the analysed syntax tree and exit\n"
          "  -v                 print the clang command line before running it\n"
          "  -h, --help         show this help\n"
          "  --version          show the version\n"
          "\n"
          "environment:\n"
          "  CLANG              clang used to compile the IR (default: clang)\n",
          f);
}

static char *default_ir_name(const char *input) {
    const char *base = strrchr(input, '/');
    base = base ? base + 1 : input;
    size_t n = strlen(base);
    if (n > 2 && strcmp(base + n - 2, ".c") == 0) n -= 2;
    return xformat("%.*s.ll", (int)n, base);
}

static int write_file(const char *path, const char *text) {
    if (strcmp(path, "-") == 0) {
        fputs(text, stdout);
        return 1;
    }
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "ccompiler: error: cannot open '%s' for writing\n", path);
        return 0;
    }
    fputs(text, f);
    int ok = fclose(f) == 0;
    if (!ok) fprintf(stderr, "ccompiler: error: failed to write '%s'\n", path);
    return ok;
}

static int run_clang(const char *ir_path, const char *output, const char *opt, const char *target, int verbose) {
    const char *clang = getenv("CLANG");
    if (!clang || !*clang) clang = "clang";
    const char *argv[16];
    int argc = 0;
    argv[argc++] = clang;
    argv[argc++] = "-Wno-override-module";
    argv[argc++] = opt;
    if (target) {
        argv[argc++] = "-target";
        argv[argc++] = target;
    }
    argv[argc++] = ir_path;
    argv[argc++] = "-o";
    argv[argc++] = output;
    argv[argc] = NULL;
    if (verbose) {
        for (int i = 0; i < argc; i++) fprintf(stderr, "%s%s", i ? " " : "", argv[i]);
        fputc('\n', stderr);
    }
    pid_t pid;
    int rc = posix_spawnp(&pid, clang, NULL, NULL, (char *const *)argv, environ);
    if (rc != 0) {
        fprintf(stderr, "ccompiler: error: cannot run '%s' (set CLANG to the clang executable)\n", clang);
        return 0;
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) return 0;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "ccompiler: error: '%s' failed to compile the generated IR\n", clang);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *input = NULL, *output = NULL, *target = NULL, *opt = "-O0";
    int emit_ir = 0, emit_tokens = 0, emit_ast = 0, verbose = 0;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-o") || !strcmp(a, "--target")) {
            if (i + 1 >= argc) {
                fprintf(stderr, "ccompiler: error: missing argument to '%s'\n", a);
                return 2;
            }
            if (a[1] == 'o') output = argv[++i];
            else target = argv[++i];
        } else if (!strcmp(a, "-S")) {
            emit_ir = 1;
        } else if (!strcmp(a, "-O0") || !strcmp(a, "-O1") || !strcmp(a, "-O2") || !strcmp(a, "-O3")) {
            opt = a;
        } else if (!strcmp(a, "--emit-tokens")) {
            emit_tokens = 1;
        } else if (!strcmp(a, "--emit-ast")) {
            emit_ast = 1;
        } else if (!strcmp(a, "-v")) {
            verbose = 1;
        } else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            usage(stdout);
            return 0;
        } else if (!strcmp(a, "--version")) {
            printf("ccompiler %s\n", CCOMPILER_VERSION);
            return 0;
        } else if (a[0] == '-' && a[1] != '\0') {
            fprintf(stderr, "ccompiler: error: unknown option '%s'\n", a);
            usage(stderr);
            return 2;
        } else if (input) {
            fprintf(stderr, "ccompiler: error: only one input file is supported\n");
            return 2;
        } else {
            input = a;
        }
    }
    if (!input) {
        usage(stderr);
        return 2;
    }

    int status = 1;
    TokenArray *toks = tokenize_file(input);
    if (!toks) {
        fprintf(stderr, "ccompiler: error: cannot read '%s'\n", input);
        goto done;
    }
    if (emit_tokens) {
        print_tokens(toks);
        status = error_count() ? 1 : 0;
        goto done;
    }
    if (error_count()) goto done; /* lexical errors: don't parse garbage */

    Program *prog = parse_program(toks);
    if (error_count()) goto done;
    if (!analyze_program(prog)) goto done;
    if (emit_ast) {
        print_ast(prog);
        status = 0;
        goto done;
    }

    CodegenOptions cg = {input, target};
    char *ir = generate_ir(prog, &cg);

    if (emit_ir) {
        if (!output) output = default_ir_name(input);
        status = write_file(output, ir) ? 0 : 1;
        free(ir);
        goto done;
    }

    if (!output) output = "a.out";
    const char *tmpdir = getenv("TMPDIR");
    if (!tmpdir || !*tmpdir) tmpdir = "/tmp";
    char *tmp = xformat("%s/ccompilerXXXXXX.ll", tmpdir);
    int fd = mkstemps(tmp, 3);
    if (fd < 0) {
        fprintf(stderr, "ccompiler: error: cannot create a temporary file in %s\n", tmpdir);
        free(ir);
        goto done;
    }
    close(fd);
    if (write_file(tmp, ir) && run_clang(tmp, output, opt, target, verbose)) status = 0;
    unlink(tmp);
    free(ir);

done:
    arena_free_all();
    return status;
}
