int main(void) {
    int a = 1;
    int arr[3];
    a + 1 = 5;
    arr = 0;
    3++;
    return a;
}
// expect: 4:7: error: expression is not assignable (assignment requires an lvalue)
// expect: 5:5: error: array type 'int[3]' is not assignable
// expect: 6:5: error: expression is not assignable (increment requires an lvalue)
