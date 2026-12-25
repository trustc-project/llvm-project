#include <stdlib.h>

/* memory leak: allocation is never freed */
int main(void)
{
    int *p = malloc(100 * sizeof(int));
    p[0] = 1;
    return 0;          /* p leaked (reported at exit) */
}
