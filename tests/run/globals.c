#include <stdio.h>

int counter;
int start = 100;
long big = 1L << 40;
char initial = 'G';
int table[5] = {1, 1, 2, 3, 5};
int zeros[4];
char word[] = "global";
char *message = "pointer to literal";
int *nowhere = 0;
int matrix[2][2] = {{1, 2}, {3, 4}};

void bump(void) { counter++; }

int main(void) {
    for (int i = 0; i < 5; i++) bump();
    printf("%d %d %ld %c\n", counter, start, big, initial);
    int s = 0;
    for (int i = 0; i < 5; i++) s += table[i];
    printf("%d %d\n", s, zeros[3]);
    printf("%s %s %ld\n", word, message, sizeof(word));
    printf("%d\n", nowhere == 0);
    table[0] = 50;
    start -= table[0];
    printf("%d %d\n", start, matrix[1][0]);
    return counter + start;
}
