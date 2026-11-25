#include <stdio.h>

int combine();

int main() {
    int r = combine(6, 7);
    printf("%d\n", r);
    return r;
}

int combine(int a, int b) { return a * 10 + b; }
