
/*
 * Simple test: unlock -> write pattern
 * Two threads, one unlocks and another writes without lock.
 *
 * Build: wac -mop race_simple.mop test_race_simple.c -o test_race_simple -concurrent
 * Run:   ./test_race_simple
 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

int shared_data = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

void* writer_thread(void* arg) {
    pthread_mutex_lock(&mutex);
    shared_data = 1;
    printf("Writer: set shared_data = %d\n", shared_data);
    pthread_mutex_unlock(&mutex);
    return NULL;
}

void* unsafe_writer_thread(void* arg) {
    usleep(1000);
    shared_data = 2;  /* Write without lock! */
    printf("Unsafe writer: set shared_data = %d (no lock)\n", shared_data);
    return NULL;
}

int main() {
    pthread_t t1, t2;

    printf("Testing pattern: unlock -> write\n\n");

    pthread_create(&t1, NULL, writer_thread, NULL);
    pthread_create(&t2, NULL, unsafe_writer_thread, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("\nFinal shared_data = %d\n", shared_data);
    return 0;
}
