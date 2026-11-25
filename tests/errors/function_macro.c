#define MAX(a, b) ((a) > (b) ? (a) : (b))
#include "local.h"
#if 1
int main(void) { return 0; }
// expect: 1:1: error: function-like macros are not supported
// expect: 2:1: error: unsupported header 'local.h' (built-in: stdio.h, stdlib.h, string.h, ctype.h, stddef.h)
// expect: 3:2: error: unsupported preprocessing directive '#if'
