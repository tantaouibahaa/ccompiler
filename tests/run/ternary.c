#include <stdio.h>

int sign(int x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }

int max3(int a, int b, int c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); }

int main(void) {
    printf("%d %d %d\n", sign(-5), sign(0), sign(9));
    printf("%d %d %d\n", max3(1, 2, 3), max3(9, 2, 3), max3(1, 8, 3));
    int i;
    for (i = 0; i < 4; i++) printf("%s", i % 2 ? "odd " : "even ");
    printf("\n");
    char *msg = 0;
    char *s = msg ? msg : "default";
    printf("%s\n", s);
    long big = 1 ? 5000000000L : 0;
    printf("%ld\n", big);
    return sign(-3) + 2;
}
