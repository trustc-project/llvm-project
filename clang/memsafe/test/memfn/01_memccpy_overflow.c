#include <string.h>

/* out-of-bounds: memccpy copies up to 16 bytes into an 8-byte buffer */
int main(void)
{
    char dst[8];
    char src[20] = "0123456789abcdef";
    memccpy(dst, src, 'z', 16);
    return dst[0];
}
