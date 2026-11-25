int g;
int g = 1;
int g = 2;

int f(void) { return 1; }
int f(void) { return 2; }

int main(void) {
    int x = 1;
    int x = 2;
    return x;
}
// expect: 3:5: error: redefinition of 'g'
// expect: 6:5: error: redefinition of function 'f'
// expect: 10:9: error: redefinition of 'x'
