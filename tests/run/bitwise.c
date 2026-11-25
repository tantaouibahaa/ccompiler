#include <stdio.h>

int main(void) {
    int x = 0x5A, y = 0x0F;
    printf("%d %d %d %d\n", x & y, x | y, x ^ y, ~x);
    printf("%d %d\n", 1 << 10, 1024 >> 3);
    printf("%d\n", -16 >> 2);
    printf("%d\n", (x & 0xF0) >> 4);
    int flags = 0;
    flags |= 1 << 3;
    flags |= 1 << 5;
    flags &= ~(1 << 3);
    flags ^= 0xFF;
    printf("%d\n", flags);
    int count = 0, v = 0x7F3A;
    while (v) {
        count += v & 1;
        v >>= 1;
    }
    printf("popcount=%d\n", count);
    return x ^ y;
}
