#include <stdio.h>

int is_odd(int n);

int is_even(int n) {
    if (n == 0) return 1;
    return is_odd(n - 1);
}

int is_odd(int n) {
    if (n == 0) return 0;
    return is_even(n - 1);
}

int main(void) {
    int i;
    for (i = 0; i < 8; i++) printf("%d:%s ", i, is_even(i) ? "even" : "odd");
    printf("\n");
    return is_odd(77);
}
