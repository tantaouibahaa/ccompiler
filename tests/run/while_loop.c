#include <stdio.h>

int main(void) {
    int n = 0, sum = 0;
    while (n < 100) {
        sum += n;
        n++;
    }
    printf("%d\n", sum);
    int digits = 0, v = 1234567;
    while (v > 0) {
        v /= 10;
        digits++;
    }
    printf("%d\n", digits);
    int i = 10;
    while (i--) printf("%d ", i);
    printf("\n");
    while (0) {
        printf("never\n");
    }
    return digits;
}
