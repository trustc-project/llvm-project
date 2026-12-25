#include <stdlib.h>

/* null-pointer dereference: write through NULL */
int main(void)
{
    int *p = NULL;
    *p = 1;            /* null-pointer-deref */
    return 0;
}
