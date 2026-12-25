#include <stdio.h>

/* out-of-bounds: fgets bound (n=16) exceeds the 8-byte destination */
int main(void)
{
    char dst[8];
    FILE *f = fopen("/dev/null", "r");
    fgets(dst, 16, f);
    return dst[0];
}
