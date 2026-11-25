#include <stdio.h>

void sort(int *a, int n) {
    for (int i = 0; i < n - 1; i++) {
        int swapped = 0;
        for (int j = 0; j < n - 1 - i; j++) {
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
                swapped = 1;
            }
        }
        if (!swapped) break;
    }
}

int main(void) {
    int data[12] = {42, -7, 19, 0, 88, 3, 3, -50, 1000, 12, 7, 64};
    sort(data, 12);
    for (int i = 0; i < 12; i++) printf("%d%c", data[i], i == 11 ? '\n' : ' ');
    return data[0] + 50;
}
