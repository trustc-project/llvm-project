#include <stdlib.h>

/* double-free: the second free goes through an alias */
int main(void)
{
    int *p = malloc(sizeof(int));
    int *q = p;
    free(p);
    free(q);           /* double-free (via alias) */
    return 0;
}
