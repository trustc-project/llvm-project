#include <stdlib.h>

/* out-of-bounds: heap write far past the end */
int main(void)
{
    int *p = malloc(2 * sizeof(int));
    p[50] = 1;         /* out-of-bounds write */
    free(p);
    return 0;
}
