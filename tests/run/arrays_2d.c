#include <stdio.h>

int main(void) {
    int a[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int b[3][2] = {{7, 8}, {9, 10}, {11, 12}};
    int c[2][2];
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            c[i][j] = 0;
            for (int k = 0; k < 3; k++) c[i][j] += a[i][k] * b[k][j];
        }
    for (int i = 0; i < 2; i++) printf("%d %d\n", c[i][0], c[i][1]);
    int grid[4][4] = {{1}, {0, 1}, {0, 0, 1}, {0, 0, 0, 1}};
    int trace = 0;
    for (int i = 0; i < 4; i++) trace += grid[i][i];
    printf("trace=%d\n", trace);
    printf("%ld %ld\n", sizeof(grid), sizeof(grid[0]));
    char names[3][6] = {"ann", "bob", "carol"};
    for (int i = 0; i < 3; i++) printf("%s ", names[i]);
    printf("\n");
    int *row = a[1];
    printf("%d\n", row[2]);
    return c[1][1] % 256;
}
