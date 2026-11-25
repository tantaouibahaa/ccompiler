int f(void) { return 1; }

int main(void) {
    int x = f;
    f, x;
    for (; x; f) x = 0;
    f;
    return x;
}
// expect: 4:13: error: function 'f' used as a value (function pointers are not supported)
// expect: 5:5: error: function 'f' used as a value (function pointers are not supported)
// expect: 6:15: error: function 'f' used as a value (function pointers are not supported)
// expect: 7:5: error: function 'f' used as a value (function pointers are not supported)
