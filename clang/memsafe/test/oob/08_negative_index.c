#include <stdlib.h>

/* out-of-bounds: negative index write */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    p[-1] = 1;         /* out-of-bounds write */
    free(p);
    return 0;
}
