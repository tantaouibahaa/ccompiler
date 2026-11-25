#include <stdio.h>

int main(void) {
    int x = 10;
    x += 5;
    printf("%d\n", x);
    x -= 3;
    printf("%d\n", x);
    x *= 4;
    printf("%d\n", x);
    x /= 5;
    printf("%d\n", x);
    x %= 4;
    printf("%d\n", x);
    x <<= 6;
    printf("%d\n", x);
    x >>= 2;
    printf("%d\n", x);
    x &= 0x1C;
    printf("%d\n", x);
    x |= 0x41;
    printf("%d\n", x);
    x ^= 0xFF;
    printf("%d\n", x);
    char c = 100;
    c += 100; /* wraps in char */
    printf("%d\n", c);
    long l = 1;
    l <<= 40;
    printf("%ld\n", l);
    int a[3] = {1, 2, 3};
    int *p = a;
    p += 2;
    *p *= 7;
    p -= 1;
    printf("%d %d\n", *p, a[2]);
    int y = 3;
    int z = (y += 2) * 2;
    printf("%d %d\n", y, z);
    return x & 0x7f;
}
