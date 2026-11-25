#include <stdio.h>

int main(void) {
    int x = 6;
    printf("%d %d %d %d\n", -x, +x, !x, ~x);
    printf("%d %d\n", - -x, !!x);
    printf("%d\n", -(-x - 1));
    printf("%d\n", ~0);
    long l = 5;
    printf("%ld\n", -l * 3);
    char c = 'a';
    printf("%d\n", -c);
    return !x + 10;
}
