int main(void) {
    int x = 5;
    int y = x[2];
    return *x + y;
}
// expect: 3:14: error: subscripted value is not an array or pointer (type 'int')
// expect: 4:12: error: indirection requires pointer operand ('int' invalid)
