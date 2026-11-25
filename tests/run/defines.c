#include <stdio.h>

#define N 5
#define SQUARE_OF_N (N * N)
#define GREETING "hi from a macro"
#define NEG -3

int main(void) {
    int a[N];
    for (int i = 0; i < N; i++) a[i] = i * NEG;
    printf("%d %d %s\n", SQUARE_OF_N, a[N - 1], GREETING);
#undef N
    int N = 9; /* N is an ordinary identifier again */
    printf("%d\n", N);
    return SQUARE_OF_N;
}
