#include <stdio.h>

int main(void) {
    int total = 0;
    for (int i = 1; i <= 10; i++) total += i * i;
    printf("%d\n", total);
    int i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j <= i; j++) printf("*");
        printf("\n");
    }
    int k = 0;
    for (;;) {
        if (++k == 7) break;
    }
    printf("k=%d\n", k);
    for (int a = 0, b = 10; a < b; a++, b--) printf("(%d,%d)", a, b);
    printf("\n");
    for (int i = 0; i < 2; i++) {
        int i = 42; /* shadows the loop variable */
        printf("%d ", i);
    }
    printf("\n");
    return total % 256;
}
