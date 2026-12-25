#include <stdlib.h>

/* use-after-free: write through an alias after the original was freed */
int main(void)
{
    int *p = malloc(sizeof(int));
    int *q = p;
    free(p);
    *q = 7;            /* use-after-free (via alias) */
    return 0;
}
