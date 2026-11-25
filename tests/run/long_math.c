#include <stdio.h>

long factorial(int n) {
    long r = 1;
    for (int i = 2; i <= n; i++) r *= i;
    return r;
}

int main(void) {
    for (int i = 15; i <= 20; i++) printf("%d! = %ld\n", i, factorial(i));
    long a = 3000000000L;
    int b = 2;
    long c = a * b;
    printf("%ld\n", c);
    long m = 9223372036854775807L;
    printf("%ld\n", m);
    printf("%ld\n", -m - 1);
    long q = m / 1000000007L;
    printf("%ld %ld\n", q, m % 1000000007L);
    int i = 40;
    long shifted = 1L << i;
    printf("%ld\n", shifted >> 3);
    return (int)(factorial(5) % 256);
}
