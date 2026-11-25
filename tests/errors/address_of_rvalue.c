int main(void) {
    int x = 1;
    int *p = &(x + 1);
    int *q = &5;
    return *p + *q;
}
// expect: 3:14: error: cannot take the address of an rvalue of type 'int'
// expect: 4:14: error: cannot take the address of an rvalue of type 'int'
