#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * No Deadlock Test Program
 *
 * This program correctly uses nested locking
 * (always locks A before B), so no deadlock should occur.
 * This tests the false positive detection capability.
 */

static pthread_mutex_t mutex_A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_B = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_C = PTHREAD_MUTEX_INITIALIZER;

void *correct_thread1(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);

    printf("Thread 1: Working with A and B\n");

    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

void *correct_thread2(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);

    printf("Thread 2: Also works with A and B (correct order)\n");

    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

void *correct_thread3(void *arg) {
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);

    printf("Thread 3: Works with B and C\n");

    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    return NULL;
}

void *safe_nested(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);

    printf("Safe nested locking: A -> B -> C\n");

    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

int main() {
    pthread_t t1, t2, t3, t4;

    printf("No-deadlock test program starting...\n");

    pthread_create(&t1, NULL, correct_thread1, NULL);
    pthread_create(&t2, NULL, correct_thread2, NULL);
    pthread_create(&t3, NULL, correct_thread3, NULL);
    pthread_create(&t4, NULL, safe_nested, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    pthread_join(t4, NULL);

    pthread_mutex_destroy(&mutex_A);
    pthread_mutex_destroy(&mutex_B);
    pthread_mutex_destroy(&mutex_C);

    printf("No-deadlock test completed successfully.\n");
    return 0;
}
