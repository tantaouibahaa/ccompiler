int main(void) {
    int *p = undefined_a + 1;
    undefined_b = 3;
    undefined_c++;
    return *undefined_d + undefined_e[2];
}
// expect: 2:14: error: use of undeclared identifier 'undefined_a'
// expect: 3:5: error: use of undeclared identifier 'undefined_b'
// expect: 4:5: error: use of undeclared identifier 'undefined_c'
// expect: 5:13: error: use of undeclared identifier 'undefined_d'
// expect: 5:27: error: use of undeclared identifier 'undefined_e'
