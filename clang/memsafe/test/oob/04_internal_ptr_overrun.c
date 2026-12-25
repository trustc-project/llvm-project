#include <stdlib.h>

/* out-of-bounds: write via an internal pointer past its allocation */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    int *q = p + 2;    /* internal pointer */
    q[10] = 1;         /* out-of-bounds write */
    free(p);
    return 0;
}
