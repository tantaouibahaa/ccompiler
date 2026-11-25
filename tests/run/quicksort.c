#include <stdio.h>
#include <stdlib.h>

void swap(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

int partition(int *v, int lo, int hi) {
    int pivot = v[hi], i = lo;
    for (int j = lo; j < hi; j++)
        if (v[j] < pivot) swap(&v[i++], &v[j]);
    swap(&v[i], &v[hi]);
    return i;
}

void quicksort(int *v, int lo, int hi) {
    if (lo >= hi) return;
    int p = partition(v, lo, hi);
    quicksort(v, lo, p - 1);
    quicksort(v, p + 1, hi);
}

int main(void) {
    int n = 200;
    int *v = malloc(n * sizeof(int));
    long seed = 12345;
    for (int i = 0; i < n; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        v[i] = (int)(seed % 1000);
    }
    quicksort(v, 0, n - 1);
    int sorted = 1;
    for (int i = 1; i < n; i++)
        if (v[i - 1] > v[i]) sorted = 0;
    for (int i = 0; i < n; i += 20) printf("%d ", v[i]);
    printf("\nsorted=%d min=%d max=%d\n", sorted, v[0], v[n - 1]);
    free(v);
    return sorted;
}
