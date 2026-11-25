int value = 3;

int main(void) {
    int local = 2;
    return value(1) + local();
}
// expect: 5:12: error: called object 'value' is not a function (type 'int')
// expect: 5:23: error: called object 'local' is not a function (type 'int')
