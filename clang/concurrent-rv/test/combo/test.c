/* Combo test: -frv=prop.mop -frv-deadlock -frv-datarace together.
 * w1/w2 form a 2-lock-cycle (deadlock); w3 writes `shared` without any lock
 * while w1/w2 write it under lock (data race). Run under timeout in lit. */
#include <pthread.h>

int shared = 0;
pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;

void *w1(void *x) {
    pthread_mutex_lock(&a);
    pthread_mutex_lock(&b);
    shared = 1;
    pthread_mutex_unlock(&b);
    pthread_mutex_unlock(&a);
    return 0;
}

void *w2(void *x) {
    pthread_mutex_lock(&b);
    pthread_mutex_lock(&a);
    shared = 2;
    pthread_mutex_unlock(&a);
    pthread_mutex_unlock(&b);
    return 0;
}

void *w3(void *x) {
    shared = 3; /* unsynchronized write -> race vs w1/w2 */
    return 0;
}

int main(void) {
    pthread_t t1, t2, t3;
    pthread_create(&t1, 0, w1, 0);
    pthread_create(&t2, 0, w2, 0);
    pthread_create(&t3, 0, w3, 0);
    pthread_join(t1, 0);
    pthread_join(t2, 0);
    pthread_join(t3, 0);
    return 0;
}
