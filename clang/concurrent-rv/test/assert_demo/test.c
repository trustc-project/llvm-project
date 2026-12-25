
#include <stdio.h>
#include <stdlib.h>

int *alloc_buf(int n) {
    return (int *)malloc(n * sizeof(int));
}

int main() {
    int *p = alloc_buf(10);
    printf("p = %p\n", p);
    int *q = alloc_buf(0);
    printf("q = %p\n", q);
    free(p);
    free(q);
    return 0;
}
