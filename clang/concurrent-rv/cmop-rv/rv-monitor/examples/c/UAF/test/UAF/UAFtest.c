//
// Created by yaojq on 2024/5/2.
//
#include <stdlib.h>
#include <stdio.h>
#include "__RVC_UAF_Monitor.h"

int main(void) {
    __RVC_UAF_malloc();
    __RVC_UAF_free();
    __RVC_UAF_deref();

}