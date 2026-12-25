#include <stdlib.h>

/* safe: heap struct allocated, used, freed */
struct S { int a; int b; };

int main(void)
{
    struct S *p = malloc(sizeof(struct S));
    p->a = 1;
    p->b = 2;
    free(p);
    return 0;
}
