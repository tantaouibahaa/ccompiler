#include <stdio.h>

int main(void) {
    int big = 1000;
    char c = (char)big;
    printf("%d\n", c);
    long l = (long)2147483647 + 1;
    printf("%ld\n", l);
    int truncated = (int)(l * 3);
    printf("%d\n", truncated);
    long neg = -5;
    int back = (int)neg;
    printf("%d\n", back);
    char ch = -1;
    int widened = ch;
    printf("%d\n", widened);
    int x = 65;
    printf("%c\n", (char)x);
    int arr[2] = {7, 8};
    void *vp = arr;
    int *ip = (int *)vp;
    printf("%d\n", ip[1]);
    long addr = (long)ip;
    int *again = (int *)addr;
    printf("%d\n", *again);
    (void)x;
    printf("%d\n", +c);
    return (char)(200 + 100);
}
