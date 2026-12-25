/* KNOWN GAP — current instrumentation does NOT detect this (see test/README.md) */
#include <stdlib.h>

/* out-of-bounds via VARIABLE index (variable subscripts are not bounds-checked;
   constant ones like p[4] are) */
int main(void)
{
    int *p = malloc(4 * sizeof(int));
    for (int i = 0; i <= 4; i++)
        p[i] = i;      /* out-of-bounds when i == 4 — NOT detected */
    free(p);
    return 0;
}
