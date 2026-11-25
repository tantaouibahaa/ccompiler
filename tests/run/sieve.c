#include <stdio.h>

#define LIMIT 200

int main(void) {
    char composite[LIMIT + 1];
    for (int i = 0; i <= LIMIT; i++) composite[i] = 0;
    int count = 0;
    for (int i = 2; i <= LIMIT; i++) {
        if (composite[i]) continue;
        count++;
        printf("%d ", i);
        for (int j = i * i; j <= LIMIT; j += i) composite[j] = 1;
    }
    printf("\n%d primes\n", count);
    return count;
}
