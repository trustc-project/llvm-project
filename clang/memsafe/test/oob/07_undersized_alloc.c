#include <stdlib.h>

/* out-of-bounds: allocation too small for the access */
int main(void)
{
    int *p = malloc(sizeof(int));  /* room for 1 int */
    p[3] = 1;                     /* out-of-bounds write */
    free(p);
    return 0;
}
