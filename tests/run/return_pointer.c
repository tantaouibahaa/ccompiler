#include <stdio.h>

char *find(char *s, char c) {
    for (; *s; s++)
        if (*s == c) return s;
    return 0;
}

int *max_elem(int *v, int n) {
    int *best = v;
    for (int i = 1; i < n; i++)
        if (v[i] > *best) best = &v[i];
    return best;
}

int main(void) {
    char *text = "find the needle";
    char *hit = find(text, 'n');
    printf("%s|%ld\n", hit, hit - text);
    printf("%d\n", find(text, 'z') == 0);
    int v[5] = {3, 9, 2, 9, 1};
    int *m = max_elem(v, 5);
    *m = 0;
    printf("%ld %d\n", m - v, *max_elem(v, 5));
    return (int)(m - v);
}
