#include <stdio.h>

int main(void) {
    char c = 'A';
    printf("%c %d\n", c, c);
    c = c + 2;
    printf("%c\n", c);
    char lower = c - 'A' + 'a';
    printf("%c\n", lower);
    printf("%d %d %d %d\n", '\n', '\t', '\0', '\\');
    printf("%d %d %d\n", '\x41', '\101', '\'');
    char wrap = 127;
    wrap++;
    printf("%d\n", wrap);
    char big = (char)300;
    printf("%d\n", big);
    int sum = 0;
    for (char ch = 'a'; ch <= 'z'; ch++) sum += ch;
    printf("%d\n", sum);
    printf("%d\n", 'z' - 'a');
    char digit = '7';
    int value = digit - '0';
    return value;
}
