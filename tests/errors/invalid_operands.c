int main(void) {
    int a[2];
    int *p = a, *q = a;
    int x = p * 2;
    int *r = p + q;
    void *v = p;
    return x + *v + (v + 1 == 0);
}
// expect: 4:15: error: invalid operands to binary expression ('int *' and 'int')
// expect: 5:16: error: invalid operands to binary expression ('int *' and 'int *')
// expect: 7:16: error: dereferencing a 'void *' pointer
// expect: 7:24: error: arithmetic on a pointer to void
