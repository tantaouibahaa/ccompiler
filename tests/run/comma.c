#include <stdio.h>

int main(void) {
    int a, b, c;
    a = (b = 3, c = 4, b * c);
    printf("%d %d %d\n", a, b, c);
    int i, j;
    for (i = 0, j = 10; i < j; i += 2, j -= 2) printf("%d-%d ", i, j);
    printf("\n");
    int x = (1, 2, 3);
    return x + a;
}
