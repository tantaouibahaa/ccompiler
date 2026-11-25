struct point { int x; int y; };

int main(void) {
    unsigned int u = 1;
    float f;
    switch (u) { case 1: return 1; }
    return 0;
}
// expect: 1:1: error: 'struct' is not supported
// expect: 4:5: error: unsigned types are not supported
// expect: 5:5: error: 'float' is not supported
// expect: 6:5: error: 'switch' is not supported
