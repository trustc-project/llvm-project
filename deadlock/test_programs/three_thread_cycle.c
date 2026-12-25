#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

/*
 * 测试场景: 三线程循环死锁（ABC三节点环）
 * 线程1: A -> B
 * 线程2: B -> C
 * 线程3: C -> A
 * 形成循环依赖 A -> B -> C -> A，必定死锁。
 */

static pthread_mutex_t mutex_A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_B = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_C = PTHREAD_MUTEX_INITIALIZER;

void *thread1_func(void *arg) {
    pthread_mutex_lock(&mutex_A);
    usleep(1000);
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

void *thread2_func(void *arg) {
    pthread_mutex_lock(&mutex_B);
    usleep(1000);
    pthread_mutex_lock(&mutex_C);
    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    return NULL;
}

void *thread3_func(void *arg) {
    pthread_mutex_lock(&mutex_C);
    usleep(1000);
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_unlock(&mutex_A);
    pthread_mutex_unlock(&mutex_C);
    return NULL;
}

int main() {
    pthread_t t1, t2, t3;
    pthread_create(&t1, NULL, thread1_func, NULL);
    pthread_create(&t2, NULL, thread2_func, NULL);
    pthread_create(&t3, NULL, thread3_func, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    pthread_mutex_destroy(&mutex_A);
    pthread_mutex_destroy(&mutex_B);
    pthread_mutex_destroy(&mutex_C);
    return 0;
}
