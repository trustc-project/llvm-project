
#include <stdio.h>
#include <stdlib.h>

void *fake_alloc(int n) {
    return NULL;
}

int main() {
    int *p = (int *)fake_alloc(10);
    printf("p = %p\n", p);
    return 0;
}
