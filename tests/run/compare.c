#include <stdio.h>

int main(void) {
    int a = 3, b = 7;
    printf("%d %d %d %d %d %d\n", a < b, a > b, a <= b, a >= b, a == b, a != b);
    printf("%d %d\n", a <= 3, b >= 8);
    printf("%d\n", (a < b) + (b < a) + (a == 3));
    printf("%d\n", -1 < 0);
    int r = (a < b) == 1;
    return r + (a != a) + 40;
}
