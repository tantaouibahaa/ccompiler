int takes_ptr(int *p) { return *p; }

int main(void) {
    int x = 5;
    int *p = x;
    char *c = &x;
    int y = p;
    return takes_ptr(7) + y;
}
// expect: 5:14: error: incompatible integer to pointer conversion initializing 'int *' from 'int'
// expect: 6:15: error: incompatible pointer types initializing 'char *' from 'int *'
// expect: 7:13: error: incompatible pointer to integer conversion initializing 'int' from 'int *'
// expect: 8:22: error: incompatible integer to pointer conversion passing 'int *' from 'int'
