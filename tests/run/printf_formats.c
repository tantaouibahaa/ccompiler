#include <stdio.h>

int main(void) {
    printf("[%d] [%5d] [%-5d] [%05d]\n", 42, 42, 42, 42);
    printf("[%x] [%X] [%o]\n", 255, 255, 8);
    printf("[%c%c%c]\n", 'x', 'y', 'z');
    printf("[%s] [%10s] [%-10s]\n", "hi", "right", "left");
    printf("[%ld] [%ld]\n", 9000000000L, -1L);
    printf("100%%\n");
    long n = printf("abc\n");
    printf("%ld\n", n);
    puts("puts adds a newline");
    putchar('!');
    putchar('\n');
    return 0;
}
