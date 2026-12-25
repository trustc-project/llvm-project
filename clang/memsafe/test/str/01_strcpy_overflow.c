#include <string.h>

/* out-of-bounds: strcpy writes a 17-byte string (incl. NUL) into an 8-byte buffer */
int main(void)
{
    char dst[8];
    strcpy(dst, "0123456789abcdef");
    return dst[0];
}
