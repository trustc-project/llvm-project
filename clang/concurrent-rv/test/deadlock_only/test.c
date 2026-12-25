/* Standalone -frv-deadlock test (no .mop): two threads acquire two mutexes in
 * opposite orders -> a size-2 lock-order cycle. SPD-Online predicts the
 * deadlock at the conflicting acquire (before the real block), so the program
 * is run under timeout in the lit test. */
#include <pthread.h>

pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;

void *w1(void *x) {
    pthread_mutex_lock(&a);
    pthread_mutex_lock(&b);
    pthread_mutex_unlock(&b);
    pthread_mutex_unlock(&a);
    return 0;
}

void *w2(void *x) {
    pthread_mutex_lock(&b);
    pthread_mutex_lock(&a);
    pthread_mutex_unlock(&a);
    pthread_mutex_unlock(&b);
    return 0;
}

int main(void) {
    pthread_t t1, t2;
    pthread_create(&t1, 0, w1, 0);
    pthread_create(&t2, 0, w2, 0);
    pthread_join(t1, 0);
    pthread_join(t2, 0);
    return 0;
}
