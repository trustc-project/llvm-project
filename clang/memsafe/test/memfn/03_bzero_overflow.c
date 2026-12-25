#include <strings.h>

/* out-of-bounds: bzero writes 16 bytes into an 8-byte buffer */
int main(void)
{
    char s[8];
    bzero(s, 16);
    return s[0];
}
