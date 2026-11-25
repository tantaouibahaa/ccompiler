#include <stdio.h>

int main(void) {
    int i = 0;
    do {
        printf("%d ", i);
        i += 3;
    } while (i < 20);
    printf("\n");
    int ran = 0;
    do ran++; while (0);
    printf("ran=%d\n", ran);
    int n = 100, steps = 0;
    do {
        if (n % 2) {
            n = 3 * n + 1;
            continue;
        }
        n /= 2;
        steps++;
    } while (n != 1);
    printf("steps=%d\n", steps);
    return ran + steps;
}
