#include <stdlib.h>

/* use-after-free: write through a freed pointer */
int main(void)
{
    int *p = malloc(sizeof(int));
    free(p);
    *p = 1;            /* use-after-free */
    return 0;
}
