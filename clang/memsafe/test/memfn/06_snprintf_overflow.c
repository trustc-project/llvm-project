#include <stdio.h>

/* out-of-bounds: snprintf bound (n=16) exceeds the 8-byte destination */
int main(void)
{
    char dst[8];
    snprintf(dst, 16, "%s", "0123456789abcdef");
    return dst[0];
}
