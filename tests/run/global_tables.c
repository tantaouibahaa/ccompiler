#include <stdio.h>

extern int limit;
char *names[] = {"zero", "one", "two", "three"};
char *empty_slot[3];
int lookup[] = {10, 20, 30, 40, 50};
long sizes = sizeof(lookup) / sizeof(lookup[0]);
int limit = 3;
static char banner[16] = "table";

int main(void) {
    for (int i = 0; i <= limit; i++) printf("%s=%d ", names[i], lookup[i]);
    printf("\n%ld %d %s\n", sizes, empty_slot[1] == 0, banner);
    names[0] = banner;
    printf("%s\n", names[0]);
    return (int)sizes + limit;
}
