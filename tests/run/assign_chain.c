#include <stdio.h>

int main(void) {
    int a, b, c;
    a = b = c = 7;
    printf("%d %d %d\n", a, b, c);
    char ch;
    int wide;
    wide = ch = 300; /* value of the assignment is the converted char */
    printf("%d %d\n", ch, wide);
    int arr[3];
    arr[0] = arr[1] = arr[2] = -1;
    printf("%d\n", arr[0] + arr[1] + arr[2]);
    int x = 1;
    x += x *= 3;
    printf("%d\n", x);
    return a + b + c;
}
