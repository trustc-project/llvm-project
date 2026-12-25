#include <stdlib.h>

/* use-after-free: member access through a freed pointer */
struct S { int a; int b; };

int main(void)
{
    struct S *p = malloc(sizeof(struct S));
    free(p);
    p->a = 5;          /* use-after-free */
    return 0;
}
