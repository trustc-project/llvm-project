#include <stdlib.h>

/* double-free: the same pointer is freed twice */
int main(void)
{
    int *p = malloc(sizeof(int));
    free(p);
    free(p);           /* double-free */
    return 0;
}
