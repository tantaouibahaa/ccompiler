#include <stdio.h>

int main(void) {
    int a[6] = {5, 10, 15, 20, 25, 30};
    int *p = a;
    int *q = a + 5;
    printf("%d %d %d\n", *(p + 2), *(q - 1), p[3]);
    printf("%d\n", 2 [a]);
    printf("%ld\n", q - p);
    int count = 0;
    for (int *it = a; it < a + 6; it++) count += *it;
    printf("%d\n", count);
    printf("%d %d\n", p < q, q <= p);
    char s[] = "pointer";
    char *e = s;
    while (*e) e++;
    printf("len=%ld\n", e - s);
    long arr[3] = {1, 2, 3};
    long *lp = &arr[2];
    lp--;
    printf("%ld\n", *lp);
    int *mid = &a[3];
    printf("%d %d\n", mid[-1], *(mid - 3));
    return (int)(q - p);
}
