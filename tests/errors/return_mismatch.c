void v(void) {
    return 1;
}

int i(void) {
    return;
}

int main(void) { return 0; }
// expect: 2:5: error: void function 'v' should not return a value
// expect: 6:5: error: non-void function 'i' should return a value
