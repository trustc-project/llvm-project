#include <stdio.h>
#include <stdlib.h>
#include"__RVC_Stackp_Monitor.h"

int main(){


    char *s;
    __RVC_Stackp_push(s,"7");
    __RVC_Stackp_push(s,"8");
    __RVC_Stackp_pop(s,"9");
    __RVC_Stackp_pop(s,"10");
    __RVC_Stackp_pop(s,"11");

    __RVC_Stackp_push(s+4,"15");
    __RVC_Stackp_push(s+4,"16");
    __RVC_Stackp_pop(s+4,"17");
    __RVC_Stackp_pop(s+4,"18");

    __RVC_Stackp_push(s+8,"20");
    __RVC_Stackp_pop(s+8,"21");
    __RVC_Stackp_push(s+8,"22");
    __RVC_Stackp_pop(s+8,"23");

    __RVC_Stackp_push(s+12,"25");
    __RVC_Stackp_pop(s+12,"26");
    __RVC_Stackp_push(s+12,"27");
    __RVC_Stackp_pop(s+12,"28");
    __RVC_Stackp_pop(s+12,"29");
    RVC_dump();


}
