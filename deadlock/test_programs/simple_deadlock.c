#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/*
 * Simple Deadlock Test Program
 *
 * This program intentionally creates a deadlock scenario:
 * Thread 1: locks mutex A, then tries to lock mutex B
 * Thread 2: locks mutex B, then tries to lock mutex A
 *
 * This is a classic "ABBA" deadlock pattern.
 */

static pthread_mutex_t mutex_A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_B = PTHREAD_MUTEX_INITIALIZER;

void *thread1_func(void *arg) {
    printf("Thread 1: Starting\n");

    pthread_mutex_lock(&mutex_A);
    printf("Thread 1: Acquired mutex_A\n");

    usleep(100000);

    pthread_mutex_lock(&mutex_B);
    printf("Thread 1: Acquired mutex_B\n");

    pthread_mutex_unlock(&mutex_B);
    printf("Thread 1: Released mutex_B\n");

    pthread_mutex_unlock(&mutex_A);
    printf("Thread 1: Released mutex_A\n");

    return NULL;
}

void *thread2_func(void *arg) {
    printf("Thread 2: Starting\n");

    pthread_mutex_lock(&mutex_B);
    printf("Thread 2: Acquired mutex_B\n");

    usleep(100000);

    pthread_mutex_lock(&mutex_A);
    printf("Thread 2: Acquired mutex_A\n");

    pthread_mutex_unlock(&mutex_A);
    printf("Thread 2: Released mutex_A\n");

    pthread_mutex_unlock(&mutex_B);
    printf("Thread 2: Released mutex_B\n");

    return NULL;
}

int main() {
    pthread_t t1, t2;

    printf("Starting deadlock test program...\n");

    pthread_create(&t1, NULL, thread1_func, NULL);
    pthread_create(&t2, NULL, thread2_func, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("Test complete (should not reach here in deadlock case)\n");

    pthread_mutex_destroy(&mutex_A);
    pthread_mutex_destroy(&mutex_B);

    return 0;
}
