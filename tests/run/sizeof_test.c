#include <stdio.h>

int main(void) {
    int a[10];
    char c[7];
    long l;
    int *p = a;
    printf("%ld %ld %ld %ld\n", sizeof(char), sizeof(int), sizeof(long), sizeof(int *));
    printf("%ld %ld %ld %ld\n", sizeof a, sizeof c, sizeof l, sizeof p);
    printf("%ld %ld\n", sizeof(a[0]), sizeof(*p));
    printf("%ld\n", sizeof(int[3][4]));
    int n = 0;
    long s = sizeof(n++); /* not evaluated */
    printf("%ld %d\n", s, n);
    printf("%ld\n", sizeof(a) / sizeof(a[0]));
    return (int)sizeof(long);
}
