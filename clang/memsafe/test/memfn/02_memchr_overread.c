#include <string.h>

/* out-of-bounds: memchr scans 16 bytes of a 4-byte buffer */
int main(void)
{
    char s[4] = "abcd";
    char *p = (char *)memchr(s, 'x', 16);
    return p != 0;
}
