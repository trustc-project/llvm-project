#include <stdlib.h>
#include <stdio.h>
#include "__RVC_IsNullp_Monitor.h"

int main(void) {
    int* v[4], i, sum = 0;
    fprintf(stdout, "Test 1\n");
    fprintf(stderr, "Test 1\n");

    v[0] = (int *)malloc(sizeof(int)); *(v[0]) = 1;
    v[1] = (int *)malloc(sizeof(int)); *(v[1]) = 2;
    v[2] = (int *)malloc(sizeof(int)); *(v[2]) = 4;
    v[3] = (int *)malloc(sizeof(int)); *(v[3]) = 8;

    for (i = 0; i < 4; i++) {
        //__RVC_IsNullp_isNull(v,"18");
        //__RVC_IsNullp_isNull(v,"18");
        __RVC_IsNullp_deref(v+4*i,"16");
        //__RVC_IsNullp_deref(v+4*i,"16");
        sum += *(v[i]);
        __RVC_IsNullp_isNull(v+4*i,"18");
    }
    int *s =(int *) malloc(sizeof (int)*10);
    __RVC_IsNullp_isNull(s,"24");
    __RVC_IsNullp_deref(s+4,"25");

    __RVC_IsNullp_isNull(s+8,"27");
    __RVC_IsNullp_deref(s+8,"28");




    printf("sum: %d\n", sum);
}



