#include <stdlib.h>
#include <stdio.h>

/* null-pointer dereference: read through NULL */
int main(void)
{
    int *p = NULL;
    printf("%d\n", *p);  /* null-pointer-deref */
    return 0;
}
