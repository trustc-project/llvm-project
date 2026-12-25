/* out-of-bounds READ — now detected (was a known gap: reads in decl initializers were dropped) */
#include <stdlib.h>

int main(void)
{
    int *p = malloc(4 * sizeof(int));
    int x = p[4];      /* out-of-bounds read */
    (void)x;
    free(p);
    return 0;
}
