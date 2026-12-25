#include <stdlib.h>

/* safe: all accesses within bounds, properly freed */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    for (int i = 0; i < 4; i++)
        p[i] = i;
    free(p);
    return 0;
}
