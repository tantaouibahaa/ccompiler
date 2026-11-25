int main(void) {
    int x = 1;
    if (x) {
        x = 2;
    return x;
}
// expect: 8:1: error: expected '}' at end of input
