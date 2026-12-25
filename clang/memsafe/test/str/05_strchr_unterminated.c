#include <string.h>

/* out-of-bounds: strchr scans an 8-byte buffer with no NUL terminator */
int main(void)
{
    char s[8];
    memset(s, 'x', 8);
    char *p = strchr(s, 'z');
    return p != 0;
}
