#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[100];
    int n = sprintf(buf, "%d-%s-%c", 42, "mid", 'z');
    printf("%s (%d)\n", buf, n);
    char line[200];
    line[0] = 0;
    for (int i = 0; i < 5; i++) {
        char part[20];
        snprintf(part, sizeof(part), "[%d]", i * i);
        strcat(line, part);
    }
    printf("%s\n", line);
    return (int)strlen(line);
}
