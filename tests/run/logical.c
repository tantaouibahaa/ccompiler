#include <stdio.h>

int calls = 0;

int touch(int v) {
    calls = calls + 1;
    return v;
}

int main(void) {
    int r = 0;
    r = touch(0) && touch(1);
    printf("and: r=%d calls=%d\n", r, calls);
    r = touch(1) || touch(0);
    printf("or: r=%d calls=%d\n", r, calls);
    r = touch(1) && touch(2) && touch(0);
    printf("chain: r=%d calls=%d\n", r, calls);
    r = (touch(0) || touch(0)) || touch(5);
    printf("nested: r=%d calls=%d\n", r, calls);
    printf("not: %d %d %d\n", !0, !5, !!7);
    if (!(calls > 100) && (calls == 10 || calls == 9)) printf("ok\n");
    return calls;
}
