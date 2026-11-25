int n = 4;
int global = n * 2;
char *p = "ok";
int *q = &n;

int main(void) { return global; }
// expect: 2:16: error: initializer element is not a compile-time constant
// expect: 4:10: error: initializer element is not a compile-time constant
