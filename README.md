# ccompiler

A compiler for a substantial subset of C, written in C11. It turns C source into
textual LLVM IR and uses `clang` to produce a native executable. It handles
functions, recursion, loops, pointers, arrays, strings and `printf`, and its test
suite checks every program against clang.

```
$ make
$ ./ccompiler examples/nqueens.c -o nqueens && ./nqueens | tail -3
 8 queens: 92 solutions
 9 queens: 352 solutions
10 queens: 724 solutions
```

## Pipeline

```
                 ┌────────────┐  tokens   ┌──────────┐   AST    ┌──────────────┐  typed AST  ┌───────────┐  .ll   ┌───────┐
  file.c ──────▶ │ tokenizer  │ ────────▶ │  parser  │ ───────▶ │   semantic   │ ──────────▶ │  codegen  │ ─────▶ │ clang │ ──▶ a.out
                 └────────────┘           └──────────┘          └──────────────┘             └───────────┘        └───────┘
                 whole file → token       recursive descent,    scopes, types,               LLVM IR, opaque
                 array (line:col);        index lookahead,      implicit conversions,        ptr, allocas in
                 #include / #define       panic-mode recovery   lvalue/arg/return checks     the entry block
```

| Stage | Source | What it does |
|---|---|---|
| Tokenizer | `src/tokenizer/` | Reads the whole file into an array of tokens, each with a line and column. Handles decimal, octal and hex integers, character and string escapes, and every C operator including `<<=`, `->` and `...`. Also runs the small preprocessor (see below). |
| Parser | `src/parser/` | Recursive descent over the token array. Lookahead is an index, so no rewinding is needed. A syntax error is reported as `file:line:col: error: …`, then the parser skips to the next statement or declaration and continues. |
| Semantic analysis | `src/semantic/` | Resolves names with block scoping and gives every expression a type. Implicit conversions become explicit casts and array decay becomes an explicit address-of. `a[i]` and pointer arithmetic are lowered, and `sizeof` is folded to a constant. Checks lvalues, calls, returns and constant initializers. A pre-pass over function signatures lets a function be called before its definition. |
| Codegen | `src/codegen/` | Emits LLVM IR (LLVM 15+ opaque-pointer dialect). Every local and parameter gets a uniquely named `alloca` in the entry block. Conditions are computed as `i1` directly, `&&`, `\|\|` and `?:` short-circuit through `phi`, pointer arithmetic uses `getelementptr`, and nothing is emitted after a terminator. There is no hard-coded target triple. |
| Driver | `src/main.c` | Command-line handling. Writes the IR to a temporary file and runs `clang` on it. |

## Usage

```
ccompiler [options] <file.c>

  -o <path>          output path (default: a.out, or <file>.ll with -S; '-' = stdout)
  -S                 emit LLVM IR instead of linking an executable
  -O0 .. -O3         optimisation level passed to clang when linking (default -O0)
  --target <triple>  set the module's target triple (also passed to clang)
  --emit-tokens      print the token stream and exit
  --emit-ast         print the analysed syntax tree and exit
  -v                 print the clang command line before running it
```

The `CLANG` environment variable selects the clang binary (default `clang`).
The exit status is 0 on success, 1 for compile errors and 2 for bad usage.

## Supported C subset

**Types**
- `void`, `char` (signed 8-bit), `int` (32-bit) and `long` / `long long` (64-bit).
- Pointers to any of these, including `void *`.
- Arrays of any dimension.
- `const`, `volatile` and `register` are accepted and ignored.

**Declarations**
- Local and global variables, with several declarators per line (`int a = 1, *p, v[3];`).
- Array sizes may be integer constant expressions.
- Initializers can be expressions, nested `{ … }` lists (missing elements become zero) and string literals for `char` arrays. `int a[] = {…}` and `char s[] = "…"` infer the length.
- Global initializers are constant expressions or string literals.
- `static` locals, and `static` / `extern` at file scope.

**Functions**
- Definitions and prototypes, including `(void)`, old-style `()` and variadic `...` prototypes.
- Recursion and mutual recursion.
- Array parameters are adjusted to pointers.
- Calls are checked against prototypes for argument count and types. Arguments to `...` get the default promotions.

**Statements**
- Blocks, `if` / `else`, `while`, `do … while`, `for` (with a declaration in the init clause), `break`, `continue`, `return`, expression statements and empty statements.

**Expressions**
- All C operators except member access:
  - arithmetic `+ - * / %`
  - bitwise `& | ^ ~ << >>`
  - comparisons and `&& || !` (both short-circuit)
  - `++` and `--` (prefix and postfix)
  - `=` and every compound assignment (`+=` … `>>=`)
  - `?:`, the comma operator, casts, `sizeof` (of a type or an expression), unary `& * - + !`
  - indexing `a[i]` and function calls
- Pointer arithmetic works the C way: `p + n`, `p - q` and pointer comparisons.

**Literals**
- Decimal, octal and hex integers with an optional `L` suffix.
- Character constants with every C escape (`\n`, `\x41`, `\101`, …).
- String literals; adjacent literals are concatenated.

**Preprocessor (minimal)**
- `#include <stdio.h>`, `<stdlib.h>`, `<string.h>`, `<ctype.h>` and `<stddef.h>` inject built-in prototypes for common libc functions:
  - output and input: `printf`, `sprintf`, `snprintf`, `putchar`, `puts`, `getchar`
  - memory: `malloc`, `calloc`, `realloc`, `free`
  - strings: `strlen`, `strcmp`, `strcpy`, `strcat`, `memset`, `memcpy`, …
  - `ctype.h` classifiers
  - `EOF` and `NULL`
- Object-like `#define` (expanded lazily, with rescanning), `#undef` and `#pragma` (ignored).

### Not supported

- `struct`, `union`, `enum` and `typedef`.
- `unsigned` and `short` types, and floating point.
- Function pointers and parenthesized declarators.
- `switch` and `goto`.
- Function-like macros, conditional compilation (`#if`) and `#include` of user files.
- Global initializers that take an address (`int *p = &x;`).

Each of these is reported with a clear `… is not supported` diagnostic instead of being miscompiled.

`char` is always signed, which matches x86-64 and Apple arm64 but not Linux on arm64.

## Diagnostics

Errors follow the usual `file:line:col: error:` format and show the source line. Compilation continues after an error, so several problems can be reported in one run. An expression that already produced an error does not produce follow-on errors.

```
$ ./ccompiler bad.c
bad.c:2:14: error: incompatible integer to pointer conversion initializing 'int *' from 'int'
      int *p = 5;
               ^
bad.c:3:12: error: use of undeclared identifier 'undefined'
      return undefined + 1;
             ^
```

## Walkthrough: `examples/factorial.c`

```c
int factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * factorial(n - 1);
}
```

`--emit-ast` shows the tree after semantic analysis, with every expression typed:

```
  Function 'factorial' <int (int)>  @3:5
    param 'n' <int>
    body: Block  @3:22
      If  @4:5
        cond: Le : int  @4:11
          Var 'n' : int  @4:9
          Num 1 : int  @4:14
        then: Block  @4:17
          Return  @5:9
            Num 1 : int  @5:16
      Return  @7:5
        Mul : int  @7:14
          Var 'n' : int  @7:12
          Call 'factorial' : int  @7:16
            Sub : int  @7:28
              Var 'n' : int  @7:26
              Num 1 : int  @7:30
```

`-S` prints the LLVM IR. Locations are emitted as allocas, which clang's `mem2reg` turns into registers when optimising. The comparison feeds the branch as an `i1`, and the early `return` closes its block:

```llvm
define i32 @factorial(i32 %.p0) {
entry:
  %n.1 = alloca i32, align 4
  store i32 %.p0, ptr %n.1
  %t1 = load i32, ptr %n.1
  %t2 = icmp sle i32 %t1, 1
  br i1 %t2, label %L1.if.then, label %L2.if.end
L1.if.then:
  ret i32 1
L2.if.end:
  %t3 = load i32, ptr %n.1
  %t4 = load i32, ptr %n.1
  %t5 = sub i32 %t4, 1
  %t6 = call i32 @factorial(i32 %t5)
  %t7 = mul i32 %t3, %t6
  ret i32 %t7
}
```

Without `-S`, the driver hands this IR to clang. The resulting program exits with status 120.

## Showcase programs

- `examples/nqueens.c` prints all four 6×6 N-queens solutions. It then counts the solutions for boards up to 10×10 with a bitmask backtracking search.
- `examples/brainfuck.c` is a brainf\*ck interpreter. It matches brackets ahead of time, then runs an embedded "Hello World!" program and a program that prints the squares from 0 to 10000.

`make showcase` builds and runs both.

## Testing

```
make check
```

`make check` builds the compiler a second time with AddressSanitizer and UndefinedBehaviorSanitizer, then runs every test with that build. Any sanitizer report fails the test.

| Suite | Location | What is checked |
|---|---|---|
| Differential run tests | `tests/run/*.c` (56 programs) | Each program is compiled by ccompiler and by clang. Both binaries must produce the same stdout and exit status. A `<name>.in` file, if present, is fed to stdin. |
| Error tests | `tests/errors/*.c` (29 programs) | Each `// expect: LINE:COL: error: MESSAGE` line must be reported exactly, and no other errors may appear. |
| Examples | `examples/*.c` | Each example must match clang. The original examples must also exit with their known codes: test 30, factorial 120, simple_vars 15, simple 30, minimal 5, test_simple 5, advanced 105. |
| CLI | `tests/run_tests.sh cli` | Checks `-o`, `-S`, the default output names, `--target`, `--emit-*`, `-O2` and bad arguments. |

`tests/run_tests.sh run|errors|examples|cli` runs a single suite. CI runs `make check` and the showcase on `ubuntu-latest` and `macos-latest`.

## Layout

```
include/{common,tokenizer,parser,semantic,codegen}/   headers
src/common/       arena allocator, string buffers, diagnostics
src/tokenizer/    lexer and mini preprocessor
src/parser/       AST, recursive-descent parser, constant folding, AST dump
src/semantic/     type representation and semantic analysis
src/codegen/      LLVM IR generation
src/main.c        driver
tests/            run_tests.sh, run/, errors/
examples/         sample programs and the showcase programs
```

## License

MIT.
