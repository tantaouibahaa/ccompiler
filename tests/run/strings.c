#include <stdio.h>

int my_strlen(char *s) {
    int n = 0;
    while (s[n] != '\0') n++;
    return n;
}

void reverse(char *s) {
    int i = 0, j = my_strlen(s) - 1;
    while (i < j) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
        i++;
        j--;
    }
}

int main(void) {
    char *greeting = "Hello, world!";
    printf("%s (%d)\n", greeting, my_strlen(greeting));
    char buf[] = "stressed";
    reverse(buf);
    printf("%s\n", buf);
    printf("tab:\t| quote:\" | backslash:\\ | newline follows\n");
    printf("concat" "enated " "literal\n");
    char *s = "abc";
    printf("%c%c%c %d\n", s[2], s[1], s[0], s[3]);
    printf("%s\n", "literal arg");
    char empty[] = "";
    printf("[%s] %ld\n", empty, sizeof(empty));
    printf("%ld\n", sizeof("four"));
    return my_strlen(greeting);
}
