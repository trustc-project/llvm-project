#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

/*
 * 测试场景: 有序加锁（无死锁）
 * 所有线程均按 A -> B -> C 的相同顺序加锁，不会产生死锁。
 * 用于验证工具在多线程但无环依赖场景下的低误报率。
 */

static pthread_mutex_t mutex_A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_B = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_C = PTHREAD_MUTEX_INITIALIZER;

void *thread1_func(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);
    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

void *thread2_func(void *arg) {
    pthread_mutex_lock(&mutex_A);
    pthread_mutex_lock(&mutex_B);
    pthread_mutex_lock(&mutex_C);
    pthread_mutex_unlock(&mutex_C);
    pthread_mutex_unlock(&mutex_B);
    pthread_mutex_unlock(&mutex_A);
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, thread1_func, NULL);
    pthread_create(&t2, NULL, thread2_func, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_mutex_destroy(&mutex_A);
    pthread_mutex_destroy(&mutex_B);
    pthread_mutex_destroy(&mutex_C);
    return 0;
}
