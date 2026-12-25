#include <string.h>

/* out-of-bounds: strrchr scans an 8-byte buffer with no NUL terminator */
int main(void)
{
    char s[8];
    memset(s, 'x', 8);
    char *p = strrchr(s, 'z');
    return p != 0;
}
