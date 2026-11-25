int add(int a, int b) { return a + b; }

int main(void) {
    int x = add(1);
    int y = add(1, 2, 3);
    return x + y;
}
// expect: 4:13: error: too few arguments to function call 'add', expected 2, have 1
// expect: 5:13: error: too many arguments to function call 'add', expected 2, have 3
