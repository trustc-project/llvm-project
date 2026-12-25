#include <string.h>

/* out-of-bounds: strcmp reads an 8-byte buffer with no NUL terminator */
int main(void)
{
    char a[8];
    memset(a, 'x', 8);
    char b[] = "y";
    int c = strcmp(a, b);
    return c;
}
