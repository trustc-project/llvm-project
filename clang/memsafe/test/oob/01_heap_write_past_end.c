#include <stdlib.h>

/* out-of-bounds: heap write one element past the end */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    p[4] = 1;          /* out-of-bounds write */
    free(p);
    return 0;
}
