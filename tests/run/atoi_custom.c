#include <stdio.h>
#include <stdlib.h>

int parse_int(char *s) {
    int sign = 1, v = 0;
    while (*s == ' ') s++;
    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return sign * v;
}

int main(void) {
    char *inputs[5] = {"42", "  -17", "+8", "123abc", "0"};
    int total = 0;
    for (int i = 0; i < 5; i++) {
        int mine = parse_int(inputs[i]);
        int theirs = atoi(inputs[i]);
        printf("%s -> %d %d\n", inputs[i], mine, theirs);
        total += mine;
    }
    printf("%d\n", abs(-total));
    return total;
}
