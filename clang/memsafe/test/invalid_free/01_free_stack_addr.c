#include <stdlib.h>

/* invalid-free: freeing a stack (non-heap) address */
int main(void)
{
    int x = 0;
    free(&x);          /* invalid-free */
    return 0;
}
