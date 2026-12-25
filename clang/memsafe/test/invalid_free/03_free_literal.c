#include <stdlib.h>

/* invalid-free: freeing a garbage / non-pointer address */
int main(void)
{
    free((void *)0x12345);  /* invalid-free */
    return 0;
}
