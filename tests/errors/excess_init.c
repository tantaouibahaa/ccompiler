int main(void) {
    int a[2] = {1, 2, 3};
    char s[3] = "toolong";
    int x = {1, 2};
    return a[0] + s[0] + x;
}
// expect: 2:23: error: excess elements in array initializer
// expect: 3:17: error: initializer-string for char array is too long
// expect: 4:13: error: excess elements in scalar initializer
