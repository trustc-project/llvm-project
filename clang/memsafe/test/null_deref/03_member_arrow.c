#include <stdlib.h>

/* null-pointer dereference: member access through NULL */
struct S { int a; };

int main(void)
{
    struct S *p = NULL;
    p->a = 1;          /* null-pointer-deref */
    return 0;
}
