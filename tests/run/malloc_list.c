#include <stdio.h>
#include <stdlib.h>

int *make_squares(int n) {
    int *v = malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) v[i] = i * i;
    return v;
}

int main(void) {
    int n = 20;
    int *sq = make_squares(n);
    long total = 0;
    for (int i = 0; i < n; i++) total += sq[i];
    printf("%ld\n", total);
    free(sq);
    char **words = malloc(3 * sizeof(char *));
    words[0] = "alpha";
    words[1] = "beta";
    words[2] = "gamma";
    for (int i = 2; i >= 0; i--) printf("%s ", words[i]);
    printf("\n");
    free(words);
    int *grown = calloc(4, sizeof(int));
    grown = realloc(grown, 8 * sizeof(int));
    for (int i = 0; i < 8; i++) grown[i] = i + 1;
    printf("%d\n", grown[7] + grown[0]);
    free(grown);
    return (int)(total % 256);
}
