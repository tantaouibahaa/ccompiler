int main(void) {
    break;
    if (1) continue;
    return 0;
}
// expect: 2:5: error: 'break' statement not in loop
// expect: 3:12: error: 'continue' statement not in loop
