#include <stdlib.h>

/* use-after-free: subscript write after free */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    free(p);
    p[2] = 9;          /* use-after-free */
    return 0;
}
