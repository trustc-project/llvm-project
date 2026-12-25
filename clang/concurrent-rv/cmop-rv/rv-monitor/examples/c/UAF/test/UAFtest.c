//
// Created by yaojq on 2024/3/16.
//

#include <stdlib.h>
#include <stdio.h>
#include "__RVC_UAF_Monitor.h"

int main(void) {
    int* v[4], i, sum = 0;
    fprintf(stdout, "Test 1\n");
    fprintf(stderr, "Test 1\n");

    v[0] = (int *)malloc(sizeof(int)); *(v[0]) = 1;
    v[1] = (int *)malloc(sizeof(int)); *(v[1]) = 2;
    v[2] = (int *)malloc(sizeof(int)); *(v[2]) = 4;
    v[3] = (int *)malloc(sizeof(int)); *(v[3]) = 8;

    for (i = 0; i < 4; i++) {
        __RVC_UAF_malloc(v,"20");

        sum += *(v[i]);
        __RVC_UAF_free(v,"23");
        __RVC_UAF_deref(v,"24");
    }

    printf("sum: %d\n", sum);
}



