#include <stdlib.h>

/* memory leak: pointer is overwritten, the first block is lost */
int main(void)
{
    int *p = malloc(10 * sizeof(int));
    p = malloc(10 * sizeof(int));  /* first block leaked */
    return 0;
}
