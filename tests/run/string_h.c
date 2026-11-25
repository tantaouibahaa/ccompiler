#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[64];
    strcpy(buf, "hello");
    strcat(buf, ", ");
    strcat(buf, "libc");
    printf("%s %ld\n", buf, strlen(buf));
    printf("%d %d %d\n", strcmp("abc", "abd") < 0, strcmp("b", "a") > 0, strcmp("same", "same"));
    printf("%d\n", strncmp("prefix-one", "prefix-two", 6));
    char *comma = strchr(buf, ',');
    printf("%s\n", comma);
    char zeros[8];
    memset(zeros, 'z', 7);
    zeros[7] = 0;
    printf("%s\n", zeros);
    int src[4] = {1, 2, 3, 4};
    int dst[4];
    memcpy(dst, src, sizeof(src));
    printf("%d %d\n", dst[0] + dst[3], memcmp(src, dst, sizeof(src)));
    return (int)strlen(buf);
}
