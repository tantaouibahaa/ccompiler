#include <stdio.h>

int early(int x) {
    if (x > 0) {
        return 1;
        printf("never\n");
    } else {
        return -1;
    }
    return 0;
}

int loop_return(void) {
    for (int i = 0;; i++) {
        if (i == 3) return i;
    }
}

int after_break(void) {
    int n = 0;
    while (1) {
        n++;
        break;
        n += 100;
    }
    return n;
}

int main(void) {
    printf("%d %d %d %d\n", early(5), early(-5), loop_return(), after_break());
    return 3;
    return 4;
}
