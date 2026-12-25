#include <stdio.h>
#include <pthread.h>

extern int shared_counter;

void* writer(void* a) {
    shared_counter++;
    return 0;
}
