#include <stdio.h>

long widen(int x) { return x; }

char narrow(long x) { return x; }

int main(void) {
    int i = -7;
    long l = 100000L * 100000L;
    char c = 'x';
    printf("%ld\n", l + i);
    printf("%ld\n", l / i);
    printf("%d\n", c + i);
    printf("%ld\n", widen(i) * 1000000000L);
    printf("%d\n", narrow(0x1234567890L));
    printf("%d\n", i < l);
    printf("%d\n", (c * 1000) / 7);
    long mix = c + i * 2L;
    printf("%ld\n", mix);
    return narrow(l) & 0x7f;
}
