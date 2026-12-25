#include <stdlib.h>

/* invalid-free: freeing a pointer that is not the allocation base */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    free(p + 1);       /* invalid-free (non-base) */
    return 0;
}
