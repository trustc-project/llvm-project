/*
 * Lock-free publication via CAS.
 *  producer: writes `data`, then publishes `ready` with CAS (release).
 *  consumer: spins on `ready` with CAS (acquire), then reads `data`.
 * Correctly synchronised — no data race on `data`. Without atomic RMW
 * modelling, the CAS pair establishes no happens-before, so the consumer's
 * read of `data` is falsely reported as racing with the producer's write.
 */

#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

int data = 0;
int ready = 0;

void* producer(void* arg) {
    data = 42;
    __sync_val_compare_and_swap(&ready, 0, 1);
    return NULL;
}

void* consumer(void* arg) {
    while (!__sync_bool_compare_and_swap(&ready, 1, 2))
        usleep(100);
    printf("data = %d\n", data);
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, producer, NULL);
    pthread_create(&t2, NULL, consumer, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    return 0;
}
