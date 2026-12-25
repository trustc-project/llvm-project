#include <stdio.h>

/* out-of-bounds: fread reads 1*16 bytes into an 8-byte buffer */
int main(void)
{
    char dst[8];
    FILE *f = fopen("/dev/null", "r");
    fread(dst, 1, 16, f);
    return dst[0];
}
