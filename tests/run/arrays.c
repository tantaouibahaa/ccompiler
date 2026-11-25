#include <stdio.h>

int sum(int *v, int n) {
    int s = 0;
    for (int i = 0; i < n; i++) s += v[i];
    return s;
}

void fill(int v[], int n, int value) {
    for (int i = 0; i < n; i++) v[i] = value * i;
}

int main(void) {
    int a[5] = {1, 2, 3, 4, 5};
    printf("%d\n", sum(a, 5));
    int b[10] = {9, 8}; /* rest zero */
    printf("%d %d %d\n", b[0], b[1], b[9]);
    int c[] = {4, 4, 4};
    printf("%d %ld\n", sum(c, 3), sizeof(c) / sizeof(c[0]));
    int d[8];
    fill(d, 8, 3);
    printf("%d %d\n", d[7], sum(d, 8));
    char letters[4] = {'a', 'b', 'c', 0};
    printf("%s\n", letters);
    int idx = 2;
    a[idx] = a[idx - 1] + a[idx + 1];
    printf("%d\n", a[2]);
    return sum(b, 10);
}
