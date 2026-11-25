#include <stdio.h>

void swap(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

void set_via_double(int **pp, int *target) { *pp = target; }

int main(void) {
    int x = 3, y = 9;
    swap(&x, &y);
    printf("%d %d\n", x, y);
    int *p = &x;
    *p = 42;
    printf("%d\n", x);
    int **pp = &p;
    **pp = 7;
    printf("%d\n", x);
    set_via_double(&p, &y);
    *p += 1;
    printf("%d %d\n", x, y);
    int *null = 0;
    if (!null) printf("null ok\n");
    if (p != null && p == &y) printf("compare ok\n");
    return x + y;
}
