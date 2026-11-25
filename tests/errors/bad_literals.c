int main(void) {
    int a = 0x;
    int b = 09;
    int c = 12abc;
    char d = '';
    char e = 'ab';
    int f = 99999999999999999999;
    return 0;
}
// expect: 2:13: error: invalid hexadecimal constant
// expect: 3:13: error: invalid digit in octal constant
// expect: 4:13: error: invalid suffix 'abc' on integer constant
// expect: 5:14: error: empty character constant
// expect: 6:14: error: multi-character constants are not supported
// expect: 7:13: error: integer constant is too large
