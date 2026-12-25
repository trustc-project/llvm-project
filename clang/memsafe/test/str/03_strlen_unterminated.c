#include <string.h>

/* out-of-bounds: strlen walks an 8-byte buffer with no NUL terminator */
int main(void)
{
    char s[8];
    memset(s, 'x', 8);
    size_t len = strlen(s);
    return (int)len;
}
