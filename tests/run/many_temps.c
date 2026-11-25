#include <stdio.h>

int f(int a, int b, int c, int d, int e, int g, int h, int k) { return a - b + c - d + e - g + h - k; }

int main(void) {
    int a = 1, b = 2, c = 3, d = 4;
    int r = ((a + b) * (c + d) - (a - b) * (c - d)) / ((a * b) + 1) + (a << b) % (c + d) + (d >> a) * (c ^ b);
    printf("%d\n", r);
    printf("%d\n", f(1, 2, 3, 4, 5, 6, 7, 8));
    printf("%d\n", f(f(1, 1, 1, 1, 1, 1, 1, 1), 2, f(3, 0, 0, 0, 0, 0, 0, 0), 4, 5, 6, 7, 8));
    int x = a ? b ? c : d : a && b || c;
    printf("%d\n", x);
    return r;
}
