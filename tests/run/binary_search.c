#include <stdio.h>

int search(int *a, int n, int key) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == key) return mid;
        if (a[mid] < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

int main(void) {
    int a[16];
    for (int i = 0; i < 16; i++) a[i] = i * i;
    int hits = 0;
    for (int k = 0; k < 100; k++) {
        int r = search(a, 16, k);
        if (r >= 0) {
            printf("%d at %d\n", k, r);
            hits++;
        }
    }
    printf("missing: %d\n", search(a, 16, 50));
    return hits;
}
