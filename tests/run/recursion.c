#include <stdio.h>

int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

int gcd(int a, int b) {
    if (b == 0) return a;
    return gcd(b, a % b);
}

int ackermann(int m, int n) {
    if (m == 0) return n + 1;
    if (n == 0) return ackermann(m - 1, 1);
    return ackermann(m - 1, ackermann(m, n - 1));
}

long power(long base, int exp) {
    if (exp == 0) return 1;
    long half = power(base, exp / 2);
    return exp % 2 ? half * half * base : half * half;
}

int main(void) {
    for (int i = 0; i < 15; i++) printf("%d ", fib(i));
    printf("\n%d %d\n", gcd(1071, 462), gcd(17, 5));
    printf("%d\n", ackermann(2, 3));
    printf("%ld\n", power(3, 30));
    return fib(10);
}
