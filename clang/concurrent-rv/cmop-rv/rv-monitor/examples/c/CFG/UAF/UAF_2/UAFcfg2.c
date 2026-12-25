//
// Created by yaojq on 2024/3/18.
//

#include <stdlib.h>
#include <stdio.h>
#include "__RVC_UAFcfg_Monitor.h"

int main(void) {
    int* v[4], i, sum = 0;
    fprintf(stdout, "Test 1\n");
    fprintf(stderr, "Test 1\n");

    v[0] = (int *)malloc(sizeof(int)); *(v[0]) = 1;
    v[1] = (int *)malloc(sizeof(int)); *(v[1]) = 2;
    v[2] = (int *)malloc(sizeof(int)); *(v[2]) = 4;
    v[3] = (int *)malloc(sizeof(int)); *(v[3]) = 8;

    for (i = 0; i < 4; i++) {
        __RVC_UAFcfg_malloc(v,"20");

        sum += *(v[i]);
        __RVC_UAFcfg_free(v,"23");
        __RVC_UAFcfg_deref(v,"24");
    }

    __RVC_UAFcfg_malloc(v+4,"27");
    __RVC_UAFcfg_free(v+4,"28");
    __RVC_UAFcfg_deref(v+4,"29");

    __RVC_UAFcfg_malloc(v+8,"31");
    __RVC_UAFcfg_free(v+12,"32");
    __RVC_UAFcfg_deref(v+8,"33");


    __RVC_UAFcfg_deref(v+8,"35");
    __RVC_UAFcfg_deref(v+8,"36");
    __RVC_UAFcfg_deref(v+8,"37");
    __RVC_UAFcfg_free(v+8,"38");
    __RVC_UAFcfg_deref(v+8,"39");
    __RVC_UAFcfg_deref(v+8,"40");

    __RVC_UAFcfg_malloc(v+12,"43");
    __RVC_UAFcfg_free(v+12,"44");
    __RVC_UAFcfg_deref(v+12,"45");



    printf("sum: %d\n", sum);
}



