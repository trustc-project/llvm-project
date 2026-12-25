/*
 * dl_pos_01.c — 经典 AB-BA 反向加锁（预测式死锁）
 *
 * [POS] 预期输出包含: SYNC-PRESERVING DEADLOCK PREDICTED
 *
 * Thread 1: lock(A) -> lock(B) -> unlock(B) -> unlock(A)
 * Thread 2: lock(B) -> lock(A) -> unlock(A) -> unlock(B)
 *
 * Thread 2 延迟启动, 保证本次运行不真实死锁; SPDOnline 是预测式的,
 * 应推出可重放的 AB-BA 死锁并报告。
 */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

pthread_mutex_t mtxA = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mtxB = PTHREAD_MUTEX_INITIALIZER;

void *thread1(void *arg) {
    (void)arg;
    usleep(10000);
    pthread_mutex_lock(&mtxA);
    usleep(5000);
    pthread_mutex_lock(&mtxB);
    printf("Thread 1: holding A and B\n");
    pthread_mutex_unlock(&mtxB);
    pthread_mutex_unlock(&mtxA);
    return NULL;
}

void *thread2(void *arg) {
    (void)arg;
    usleep(150000); /* 延迟启动, 避免本次运行真实死锁 */
    pthread_mutex_lock(&mtxB);
    usleep(5000);
    pthread_mutex_lock(&mtxA);
    printf("Thread 2: holding B and A\n");
    pthread_mutex_unlock(&mtxA);
    pthread_mutex_unlock(&mtxB);
    return NULL;
}

int main(void) {
    pthread_t t1, t2;
    printf("=== dl_pos_01: AB-BA deadlock (predictive) ===\n");
    pthread_create(&t1, NULL, thread1, NULL);
    pthread_create(&t2, NULL, thread2, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("=== dl_pos_01: all threads finished ===\n");
    return 0;
}
