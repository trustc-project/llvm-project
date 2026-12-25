#include <string.h>

/* out-of-bounds: strstr scans an 8-byte buffer with no NUL terminator */
int main(void)
{
    char s[8];
    memset(s, 'x', 8);
    char *p = strstr(s, "y");
    return p != 0;
}
