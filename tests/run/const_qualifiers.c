#include <stdio.h>

int length(const char *s) {
    const char *p = s;
    while (*p) p++;
    return (int)(p - s);
}

static const int answer = 42;

int main(void) {
    const int local = 5;
    const char *const msg = "constant";
    printf("%d %d %d\n", length(msg), answer, local);
    return answer;
}
