#include <ctype.h>
#include <stdio.h>

int main(void) {
    char *s = "Hello World 42!";
    int digits = 0, alpha = 0, spaces = 0;
    for (int i = 0; s[i]; i++) {
        if (isdigit(s[i])) digits++;
        if (isalpha(s[i])) alpha++;
        if (isspace(s[i])) spaces++;
        putchar(toupper(s[i]));
    }
    putchar('\n');
    printf("%d %d %d\n", digits, alpha, spaces);
    return alpha;
}
