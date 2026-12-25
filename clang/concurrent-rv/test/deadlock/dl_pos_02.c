/*
 * dl_pos_02.c — 三线程三锁循环（size-3 预测式死锁）
 *
 * [POS] 预期输出包含: SYNC-PRESERVING DEADLOCK PREDICTED (size-N, k=3)
 *
 * Thread 1: lock(A) -> lock(B) -> unlock(B) -> unlock(A)
 * Thread 2: lock(B) -> lock(C) -> unlock(C) -> unlock(B)
 * Thread 3: lock(C) -> lock(A) -> unlock(A) -> unlock(C)
 *
 * 锁依赖环（size-3）: A->B (t1 持A获B), B->C (t2 持B获C), C->A (t3 持C获A)
 *
 * abstract pattern 约束全部满足:
 *   t1: ⟨t1, B, {A}⟩   t2: ⟨t2, C, {B}⟩   t3: ⟨t3, A, {C}⟩
 *   线程互异 / 锁互异 / Li 两两不交 ({A},{B},{C})
 *
 * 三个线程的持锁窗口完全错开(10ms/150ms/300ms 档), 本次运行不真实死锁;
 * size-N 检测(abstract pattern 路径)应预测该 size-3 环并报告。
 * 线程间无任何 HB 通信(无共享变量读写), 三个 acquire 的 VC 互相独立,
 * 闭包无法覆盖任何一个 C_acq -> 判据 "全部 !⊑ I" 成立 -> 报告。
 */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

pthread_mutex_t mtxA = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mtxB = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mtxC = PTHREAD_MUTEX_INITIALIZER;

void *thread1(void *arg) {
    (void)arg;
    usleep(10000);           /* 10ms 档 */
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
    usleep(150000);          /* 150ms 档 */
    pthread_mutex_lock(&mtxB);
    usleep(5000);
    pthread_mutex_lock(&mtxC);
    printf("Thread 2: holding B and C\n");
    pthread_mutex_unlock(&mtxC);
    pthread_mutex_unlock(&mtxB);
    return NULL;
}

void *thread3(void *arg) {
    (void)arg;
    usleep(300000);          /* 300ms 档 */
    pthread_mutex_lock(&mtxC);
    usleep(5000);
    pthread_mutex_lock(&mtxA);
    printf("Thread 3: holding C and A\n");
    pthread_mutex_unlock(&mtxA);
    pthread_mutex_unlock(&mtxC);
    return NULL;
}

int main(void) {
    pthread_t t1, t2, t3;
    printf("=== dl_pos_02: 3-thread lock cycle (predictive, size-3) ===\n");
    pthread_create(&t1, NULL, thread1, NULL);
    pthread_create(&t2, NULL, thread2, NULL);
    pthread_create(&t3, NULL, thread3, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    printf("=== dl_pos_02: all threads finished ===\n");
    return 0;
}
