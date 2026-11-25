#include <stdio.h>

#define N 4

void identity(int m[][N]) {
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) m[i][j] = i == j;
}

int det3(int m[3][3]) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

int main(void) {
    int id[N][N];
    identity(id);
    int sum = 0;
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) sum += id[i][j] * (i + 1);
    printf("%d\n", sum);
    int m[3][3] = {{2, -3, 1}, {2, 0, -1}, {1, 4, 5}};
    printf("det=%d\n", det3(m));
    return det3(m) % 256;
}
