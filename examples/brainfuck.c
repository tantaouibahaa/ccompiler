/*
 * A brainf*ck interpreter written in the C subset that ccompiler supports.
 * It pre-computes matching brackets, then runs two embedded programs.
 */
#include <stdio.h>
#include <string.h>

#define TAPE_SIZE 30000
#define MAX_CODE 4096

char tape[TAPE_SIZE];
int jump[MAX_CODE];

int match_brackets(char *code, int len) {
    int stack[256];
    int depth = 0;
    for (int i = 0; i < len; i++) {
        if (code[i] == '[') {
            if (depth == 256) return 0;
            stack[depth++] = i;
        } else if (code[i] == ']') {
            if (depth == 0) return 0;
            int open = stack[--depth];
            jump[open] = i;
            jump[i] = open;
        }
    }
    return depth == 0;
}

int run(char *code) {
    int len = (int)strlen(code);
    if (len > MAX_CODE || !match_brackets(code, len)) {
        printf("bad program\n");
        return -1;
    }
    memset(tape, 0, TAPE_SIZE);
    char *cell = tape;
    int steps = 0;
    for (int pc = 0; pc < len; pc++, steps++) {
        char op = code[pc];
        if (op == '>') cell++;
        else if (op == '<') cell--;
        else if (op == '+') ++*cell;
        else if (op == '-') --*cell;
        else if (op == '.') putchar(*cell);
        else if (op == '[') {
            if (!*cell) pc = jump[pc];
        } else if (op == ']') {
            if (*cell) pc = jump[pc];
        }
    }
    return steps;
}

int main(void) {
    char *hello = "++++++++[>++++[>++>+++>+++>+<<<<-]>+>+>->>+[<]<-]>>.>---.+++++++..+++.>>.<-.<.+++.------.--------.>>+.>++.";
    /* prints the squares 0..100, one per line (program by Daniel B. Cristofani) */
    char *squares = "++++[>+++++<-]>[<+++++>-]+<+[>[>+>+<<-]++>>[<<+>>-]>>>[-]++>[-]+>>>+[[-]++++++>>>]<<<[[<++++++++<++>>-]+<.<[>----<-]<]<<[>>>>>[>>>[-]+++++++++<[>-<-]+++++++++>[-[<->-]+[<<<]]<[>+<-]>]<<-]<<-]";
    int s1 = run(hello);
    int s2 = run(squares);
    printf("steps: %d %d\n", s1, s2);
    return 0;
}
