/*
 * N-queens: prints every solution for a 6x6 board, then counts the
 * solutions for boards up to 10x10 using a bitmask search.
 * Written in the C subset that ccompiler supports.
 */
#include <stdio.h>

#define MAX_N 12

int queen_col[MAX_N]; /* queen_col[row] = column of the queen in that row */
int printed;

int safe(int row, int col) {
    for (int r = 0; r < row; r++) {
        int c = queen_col[r];
        if (c == col || c - col == r - row || c - col == row - r) return 0;
    }
    return 1;
}

void print_board(int n) {
    printf("solution %d:\n", ++printed);
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) printf(queen_col[r] == c ? " Q" : " .");
        printf("\n");
    }
}

void place(int row, int n) {
    if (row == n) {
        print_board(n);
        return;
    }
    for (int col = 0; col < n; col++) {
        if (!safe(row, col)) continue;
        queen_col[row] = col;
        place(row + 1, n);
    }
}

/* Counts solutions with bitmasks of attacked columns and diagonals. */
long count(int n, int cols, int left, int right) {
    int all = (1 << n) - 1;
    if (cols == all) return 1;
    long total = 0;
    int free = ~(cols | left | right) & all;
    while (free) {
        int bit = free & -free;
        free -= bit;
        total += count(n, cols | bit, (left | bit) << 1, (right | bit) >> 1);
    }
    return total;
}

int main(void) {
    place(0, 6);
    for (int n = 1; n <= 10; n++) printf("%2d queens: %ld solutions\n", n, count(n, 0, 0, 0));
    return printed;
}
