#include <stdio.h>

int classify(int n) {
    if (n < 0)
        return -1;
    else if (n == 0)
        return 0;
    else if (n < 10)
        return 1;
    else
        return 2;
}

int main(void) {
    int i;
    for (i = -2; i < 13; i += 3) printf("%d:%d ", i, classify(i));
    printf("\n");
    int x = 5, y = 0;
    if (x > 3)
        if (x > 10)
            y = 1;
        else
            y = 2; /* dangling else binds to the inner if */
    printf("y=%d\n", y);
    if (x) {
    }
    if (0) printf("never\n");
    else printf("always\n");
    return y;
}
