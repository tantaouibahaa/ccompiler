#!/usr/bin/env bash
# Test driver for ccompiler.
#
#   tests/run_tests.sh [run|errors|examples|all]
#
#   run       tests/run/*.c are compiled by ccompiler and by clang; both
#             binaries must produce identical stdout and exit status
#             (stdin comes from <name>.in when present).
#   errors    tests/errors/*.c must be rejected. Every line of the form
#               // expect: LINE:COL: error: MESSAGE
#             must appear in the diagnostics as FILE:LINE:COL: error: MESSAGE,
#             and no other errors may be reported.
#   examples  examples/*.c must match clang, and the original examples must
#             exit with their known status codes.
#   cli       command-line behaviour: -o, -S, default output names,
#             --emit-tokens, --emit-ast, --target, bad arguments.
#
# CCOMPILER selects the compiler binary (default ./ccompiler); CLANG the
# reference compiler (default clang).
set -u

cd "$(dirname "$0")/.."
CCOMPILER=${CCOMPILER:-./ccompiler}
CLANG=${CLANG:-clang}
export CLANG
WORK=$(mktemp -d "${TMPDIR:-/tmp}/ccompiler-tests.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
failed_names=()

ok() { pass=$((pass + 1)); }
bad() {
    fail=$((fail + 1))
    failed_names+=("$1")
    echo "FAIL $1: $2"
    if [ -n "${3:-}" ] && [ -f "$3" ]; then sed 's/^/    /' "$3" | head -20; fi
}

# Runs a binary with a time limit; stdout to $2, exit status echoed.
run_limited() {
    local exe=$1 outfile=$2 infile=$3
    perl -e 'alarm shift; exec @ARGV or exit 127' 10 "$exe" <"$infile" >"$outfile" 2>/dev/null
    echo $?
}

# compare NAME SOURCE [EXPECTED_STATUS]
compare_with_clang() {
    local name=$1 src=$2 expected=${3:-}
    local input=${src%.c}.in
    [ -f "$input" ] || input=/dev/null
    local dir="$WORK/$name"
    mkdir -p "$dir"
    if ! "$CLANG" -std=c11 -w -o "$dir/ref" "$src" 2>"$dir/ref.err"; then
        bad "$name" "clang rejected the test program" "$dir/ref.err"
        return
    fi
    if ! "$CCOMPILER" "$src" -o "$dir/out" 2>"$dir/cc.err"; then
        bad "$name" "ccompiler failed" "$dir/cc.err"
        return
    fi
    if grep -q "Sanitizer\|runtime error" "$dir/cc.err"; then
        bad "$name" "sanitizer report from ccompiler" "$dir/cc.err"
        return
    fi
    local ref_status out_status
    ref_status=$(run_limited "$dir/ref" "$dir/ref.out" "$input")
    out_status=$(run_limited "$dir/out" "$dir/out.out" "$input")
    if ! cmp -s "$dir/ref.out" "$dir/out.out"; then
        diff "$dir/ref.out" "$dir/out.out" >"$dir/diff" 2>&1
        bad "$name" "stdout differs from clang" "$dir/diff"
        return
    fi
    if [ "$ref_status" != "$out_status" ]; then
        bad "$name" "exit status $out_status, clang gives $ref_status"
        return
    fi
    if [ -n "$expected" ] && [ "$out_status" != "$expected" ]; then
        bad "$name" "exit status $out_status, expected $expected"
        return
    fi
    ok
}

run_tests() {
    local n=0
    for src in tests/run/*.c; do
        [ -e "$src" ] || continue
        compare_with_clang "run/$(basename "$src" .c)" "$src"
        n=$((n + 1))
    done
    echo "run tests: $n programs"
}

error_tests() {
    local n=0
    for src in tests/errors/*.c; do
        [ -e "$src" ] || continue
        n=$((n + 1))
        local name="errors/$(basename "$src" .c)"
        local err="$WORK/$(basename "$src" .c).stderr"
        "$CCOMPILER" -S "$src" -o "$WORK/discard.ll" 2>"$err" >/dev/null
        local status=$?
        if grep -q "Sanitizer\|runtime error" "$err"; then
            bad "$name" "sanitizer report from ccompiler" "$err"
            continue
        fi
        if [ "$status" != 1 ]; then
            bad "$name" "expected exit status 1, got $status" "$err"
            continue
        fi
        local expects missing=0 count=0
        expects=$(sed -n 's|.*// expect: \(.*\)$|\1|p' "$src")
        if [ -z "$expects" ]; then
            bad "$name" "test has no '// expect:' lines"
            continue
        fi
        while IFS= read -r e; do
            count=$((count + 1))
            if ! grep -qF -- "$src:$e" "$err"; then
                echo "    missing: $src:$e"
                missing=1
            fi
        done <<<"$expects"
        local actual
        actual=$(grep -c ': error: ' "$err")
        if [ "$missing" = 1 ]; then
            bad "$name" "expected diagnostic not reported" "$err"
        elif [ "$actual" != "$count" ]; then
            bad "$name" "expected $count error(s), got $actual" "$err"
        else
            ok
        fi
    done
    echo "error tests: $n programs"
}

expected_example_status() {
    case $1 in
    test | simple) echo 30 ;;
    factorial) echo 120 ;;
    simple_vars) echo 15 ;;
    minimal | test_simple) echo 5 ;;
    advanced) echo 105 ;;
    *) echo "" ;;
    esac
}

example_tests() {
    local n=0
    for src in examples/*.c; do
        local base
        base=$(basename "$src" .c)
        compare_with_clang "examples/$base" "$src" "$(expected_example_status "$base")"
        n=$((n + 1))
    done
    echo "examples: $n programs"
}

# cli_case NAME COMMAND... : the command must succeed
cli_case() {
    local name=$1
    shift
    if "$@" >"$WORK/cli.out" 2>&1; then ok; else bad "cli/$name" "command failed: $*" "$WORK/cli.out"; fi
}

cli_tests() {
    local cc src dir
    cc=$(cd "$(dirname "$CCOMPILER")" && pwd)/$(basename "$CCOMPILER")
    src=$(pwd)/examples/factorial.c
    dir="$WORK/cli"
    mkdir -p "$dir"
    cli_case default-a.out sh -c "cd '$dir' && '$cc' '$src' && ./a.out; test \$? = 120"
    cli_case dash-o sh -c "'$cc' '$src' -o '$dir/fact' && '$dir/fact'; test \$? = 120"
    cli_case dash-S-default-name sh -c "cd '$dir' && '$cc' -S '$src' && grep -q 'define i32 @factorial(i32' factorial.ll"
    cli_case dash-S-stdout sh -c "'$cc' -S '$src' -o - | grep -q '^define i32 @main()'"
    cli_case ir-compiles sh -c "'$cc' -S '$src' -o '$dir/f.ll' && '$CLANG' -Wno-override-module '$dir/f.ll' -o '$dir/f2' && '$dir/f2'; test \$? = 120"
    cli_case no-triple-by-default sh -c "! '$cc' -S '$src' -o - | grep -q 'target triple'"
    cli_case target-flag sh -c "'$cc' -S --target x86_64-unknown-linux-gnu '$src' -o - | grep -q '^target triple = \"x86_64-unknown-linux-gnu\"'"
    cli_case emit-tokens sh -c "'$cc' --emit-tokens '$src' | grep -q 'KEYWORD int'"
    cli_case emit-ast sh -c "'$cc' --emit-ast '$src' | grep -q \"Function 'factorial' <int (int)>\""
    cli_case optimise sh -c "'$cc' -O2 '$src' -o '$dir/fo' && '$dir/fo'; test \$? = 120"
    cli_case help sh -c "'$cc' --help | grep -q '^usage: ccompiler'"
    cli_case missing-file sh -c "'$cc' '$dir/nope.c' 2>&1 | grep -q \"cannot read\"; test \$? = 0"
    cli_case missing-file-status sh -c "'$cc' '$dir/nope.c' 2>/dev/null; test \$? = 1"
    cli_case unknown-option sh -c "'$cc' --bogus '$src' 2>/dev/null; test \$? = 2"
    cli_case no-input sh -c "'$cc' 2>/dev/null; test \$? = 2"
    cli_case errors-no-output sh -c "printf 'int main(void) { return x; }\n' >'$dir/bad.c'; '$cc' '$dir/bad.c' -o '$dir/bad' 2>/dev/null; test \$? = 1 && test ! -e '$dir/bad'"
    echo "cli tests: 16 cases"
}

what=${1:-all}
case $what in
run) run_tests ;;
errors) error_tests ;;
examples) example_tests ;;
cli) cli_tests ;;
all)
    run_tests
    error_tests
    example_tests
    cli_tests
    ;;
*)
    echo "usage: $0 [run|errors|examples|cli|all]" >&2
    exit 2
    ;;
esac

echo "passed: $pass, failed: $fail"
if [ "$fail" -ne 0 ]; then
    printf '  %s\n' "${failed_names[@]}"
    exit 1
fi
