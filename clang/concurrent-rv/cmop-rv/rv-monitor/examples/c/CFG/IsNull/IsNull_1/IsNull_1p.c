#include <stdlib.h>
#include <stdio.h>
#include "__RVC_IsNull_Monitor.h"

int main(void) {
    int* v[4], i, sum = 0;
    fprintf(stdout, "Test 1\n");
    fprintf(stderr, "Test 1\n");

    v[0] = (int *)malloc(sizeof(int)); *(v[0]) = 1;
    v[1] = (int *)malloc(sizeof(int)); *(v[1]) = 2;
    v[2] = (int *)malloc(sizeof(int)); *(v[2]) = 4;
    v[3] = (int *)malloc(sizeof(int)); *(v[3]) = 8;

    for (i = 0; i < 4; i++) {
        __RVC_IsNull_deref(v,"16");
        sum += *(v[i]);
       // __RVC_IsNull_isNull(v,"18");
    }

    printf("sum: %d\n", sum);
}



