#include <strings.h>

/* out-of-bounds: bcopy reads 16 bytes from a 4-byte source */
int main(void)
{
    char src[4] = "abcd";
    char dst[32];
    bcopy(src, dst, 16);
    return dst[0];
}
