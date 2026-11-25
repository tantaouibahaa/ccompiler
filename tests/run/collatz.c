#include <stdio.h>

int steps(long n) {
    int s = 0;
    while (n != 1) {
        n = n % 2 == 0 ? n / 2 : 3 * n + 1;
        s++;
    }
    return s;
}

int main(void) {
    int best = 0, best_n = 0;
    for (int n = 1; n < 10000; n++) {
        int s = steps(n);
        if (s > best) {
            best = s;
            best_n = n;
        }
    }
    printf("longest chain below 10000: %d (%d steps)\n", best_n, best);
    return best % 256;
}
