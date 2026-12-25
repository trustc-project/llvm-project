#include <stdlib.h>

/* out-of-bounds READ past a heap allocation (now detected via the subscript
   climb fix — reads through p[i] are bounds-checked just like writes). */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    int x = p[4];      /* out-of-bounds read */
    (void)x;
    free(p);
    return 0;
}
