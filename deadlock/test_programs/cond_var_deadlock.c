// Test: condition variable deadlock (circular wait on cond vars)
// Thread A: holds mutex1, waits on cond1
// Thread B: holds mutex2, waits on cond2
// Thread A should signal cond2 (but needs mutex2)
// Thread B should signal cond1 (but needs mutex1)
#include <pthread.h>

pthread_mutex_t mutex1 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex2 = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond1 = PTHREAD_COND_INITIALIZER;
pthread_cond_t cond2 = PTHREAD_COND_INITIALIZER;

void *threadA(void *arg) {
    pthread_mutex_lock(&mutex1);
    pthread_cond_wait(&cond1, &mutex1);
    pthread_cond_signal(&cond2);
    pthread_mutex_unlock(&mutex1);
    return NULL;
}

void *threadB(void *arg) {
    pthread_mutex_lock(&mutex2);
    pthread_cond_wait(&cond2, &mutex2);
    pthread_cond_signal(&cond1);
    pthread_mutex_unlock(&mutex2);
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, threadA, NULL);
    pthread_create(&t2, NULL, threadB, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    return 0;
}
