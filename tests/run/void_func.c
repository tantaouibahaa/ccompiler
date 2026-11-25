#include <stdio.h>

int total;

void add(int v) {
    if (v < 0) return;
    total += v;
}

void print_line(char *s) {
    printf("%s\n", s);
    return;
}

void nothing(void) {}

int main(void) {
    add(5);
    add(-100);
    add(10);
    nothing();
    print_line("done");
    return total;
}
