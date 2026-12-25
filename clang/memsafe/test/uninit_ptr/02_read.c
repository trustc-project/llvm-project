#include <stdio.h>

/* uninitialized pointer: read before any assignment */
int main(void)
{
    int *p;            /* uninitialized */
    printf("%d\n", *p);  /* use of uninitialized pointer */
    return 0;
}
