#include <stdio.h>

int main(void) {
    int a = 17, b = 5, c = -17;
    printf("%d %d %d %d %d\n", a + b, a - b, a * b, a / b, a % b);
    printf("%d %d %d %d\n", c / b, c % b, a / -b, a % -b);
    printf("%d\n", 2 + 3 * 4 - 10 / 2 % 3);
    printf("%d\n", (2 + 3) * (4 - 10) / 2);
    printf("%d\n", -a * -b);
    printf("%d\n", 1 - 2 - 3);
    printf("%d\n", 100 / 10 / 5);
    return (a * b) % 256;
}
