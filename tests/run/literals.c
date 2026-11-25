#include <stdio.h>

int main(void) {
    printf("%d %d %d\n", 0x1F, 0XfF, 0x0);
    printf("%d %d\n", 017, 0);
    printf("%ld %ld\n", 123L, 0x7fffffffffffffffL);
    printf("%ld\n", 4294967296);
    printf("%d\n", 2147483647);
    printf("%d %d\n", '\a', '\v');
    printf("%s\n", "\x48\x69\041");
    return 0x2A;
}
