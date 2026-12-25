#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/*
 * Complex Deadlock Test Program
 *
 * This program creates multiple deadlock scenarios:
 * 1. Three-way circular deadlock (A->B->C->A)
 * 2. Nested lock acquisitions
 * 3. Mixed read/write lock deadlock
 */

static pthread_mutex_t mutex_A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_B = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_C = PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t rwlock_X = PTHREAD_RWLOCK_INITIALIZER;
static pthread_rwlock_t rwlock_Y = PTHREAD_RWLOCK_INITIALIZER;

void *thread_abc(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);

    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

void *thread_bca(void *arg) {
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);
    pthread_mutex_lock(&mutex_A);

    pthread_mutex_unlock(&mutex_A);
    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    return NULL;
}

void *thread_cab(void *arg) {
    pthread_mutex_lock(&mutex_C);
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);

    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    pthread_mutex_unlock(&mutex_C);
    return NULL;
}

void *thread_rw_deadlock(void *arg) {
    pthread_rwlock_wrlock(&rwlock_X);
    usleep(50000);
    pthread_rwlock_rdlock(&rwlock_Y);

    pthread_rwlock_unlock(&rwlock_Y);
    pthread_rwlock_unlock(&rwlock_X);
    return NULL;
}

void *thread_rw_deadlock2(void *arg) {
    pthread_rwlock_wrlock(&rwlock_Y);
    usleep(50000);
    pthread_rwlock_rdlock(&rwlock_X);

    pthread_rwlock_unlock(&rwlock_X);
    pthread_rwlock_unlock(&rwlock_Y);
    return NULL;
}

void *nested_lock_thread(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);

    pthread_mutex_lock(&mutex_C);
    pthread_mutex_unlock(&mutex_C);

    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

int main() {
    pthread_t t1, t2, t3, t4, t5, t6;

    printf("Complex deadlock test program starting...\n");

    pthread_create(&t1, NULL, thread_abc, NULL);
    pthread_create(&t2, NULL, thread_bca, NULL);
    pthread_create(&t3, NULL, thread_cab, NULL);
    pthread_create(&t4, NULL, thread_rw_deadlock, NULL);
    pthread_create(&t5, NULL, thread_rw_deadlock2, NULL);
    pthread_create(&t6, NULL, nested_lock_thread, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    pthread_join(t4, NULL);
    pthread_join(t5, NULL);
    pthread_join(t6, NULL);

    pthread_mutex_destroy(&mutex_A);
    pthread_mutex_destroy(&mutex_B);
    pthread_mutex_destroy(&mutex_C);
    pthread_rwlock_destroy(&rwlock_X);
    pthread_rwlock_destroy(&rwlock_Y);

    return 0;
}
