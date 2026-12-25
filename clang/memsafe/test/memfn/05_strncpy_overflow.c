#include <string.h>

/* out-of-bounds: strncpy writes 16 bytes into an 8-byte buffer */
int main(void)
{
    char dst[8];
    char src[20] = "0123456789abcdef";
    strncpy(dst, src, 16);
    return dst[0];
}
