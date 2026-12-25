#include <string.h>

/* out-of-bounds: strcat appends 10 bytes to a 2-byte string in an 8-byte buffer */
int main(void)
{
    char dst[8] = "ab";
    strcat(dst, "0123456789");
    return dst[0];
}
