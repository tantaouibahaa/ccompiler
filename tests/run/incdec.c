#include <stdio.h>

int main(void) {
    int i = 5;
    int a = i++;
    int b = ++i;
    int c = i--;
    int d = --i;
    printf("%d %d %d %d %d\n", a, b, c, d, i);
    int arr[4] = {10, 20, 30, 40};
    int *p = arr;
    int x = *p++;
    int y = *++p;
    int z = (*p)++;
    printf("%d %d %d %d\n", x, y, z, arr[2]);
    char ch = 'a';
    ch++;
    ++ch;
    printf("%c\n", ch);
    long big = 2147483647;
    big++;
    printf("%ld\n", big);
    return i;
}
