/* use-after-free READ — now detected (was a known gap: reads in decl initializers were dropped) */
#include <stdlib.h>

/* use-after-free READ (reads after free are not detected; writes are) */
int main(void)
{
    int *p = malloc(sizeof(int));
    free(p);
    int x = *p;        /* use-after-free read */
    (void)x;
    return 0;
}
