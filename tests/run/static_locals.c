#include <stdio.h>

int next_id(void) {
    static int id = 100;
    return id++;
}

int calls(void) {
    static int n;
    n += 1;
    return n;
}

static int helper(int x) { return x * 2; }

int main(void) {
    printf("%d %d %d\n", next_id(), next_id(), next_id());
    calls();
    calls();
    printf("%d\n", calls());
    printf("%d\n", helper(21));
    return calls();
}
