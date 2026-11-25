#include <stdio.h>

int main(void) {
    int i, j, found = -1;
    for (i = 0; i < 100; i++) {
        if (i % 7 != 0) continue;
        if (i > 50) {
            found = i;
            break;
        }
    }
    printf("found=%d\n", found);
    int pairs = 0;
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            if (j > i) break;
            if ((i + j) % 3 == 0) continue;
            pairs++;
        }
    }
    printf("pairs=%d\n", pairs);
    int n = 0;
    while (1) {
        n++;
        if (n < 5) continue;
        do {
            n += 10;
            if (n > 30) break;
        } while (1);
        break;
    }
    printf("n=%d\n", n);
    return found;
}
