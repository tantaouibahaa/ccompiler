int f(int a);
long f(int a) { return a; }

int g(int a, int b);
int g(int a) { return a; }

int main(void) { return 0; }
// expect: 2:6: error: conflicting types for 'f' (previously 'int (int)', now 'long (int)')
// expect: 5:5: error: conflicting types for 'g' (previously 'int (int, int)', now 'int (int)')
