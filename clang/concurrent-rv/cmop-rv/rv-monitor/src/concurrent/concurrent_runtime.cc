#include "concurrent_runtime.h"
#include <stdio.h>

void __concurrent_lock(pthread_t tid, void* lock_id, const char* loc) {
    printf("[LOCK] tid=%lu, lock=%p, loc=%s\n", (unsigned long)tid, lock_id, loc);
}

void acquire(pthread_t tid, void* lock_id, const char* loc) {
    printf("[ACQUIRE] tid=%lu, lock=%p, loc=%s\n", (unsigned long)tid, lock_id, loc);
}

void __concurrent_unlock(pthread_t tid, void* lock_id, const char* loc) {
    printf("[UNLOCK] tid=%lu, lock=%p, loc=%s\n", (unsigned long)tid, lock_id, loc);
}

void __concurrent_signal(pthread_t tid, void* cond_id, const char* loc) {
    printf("[SIGNAL] tid=%lu, cond=%p, loc=%s\n", (unsigned long)tid, cond_id, loc);
}

void __concurrent_wait(pthread_t tid, void* cond_id, const char* loc) {
    printf("[WAIT] tid=%lu, cond=%p, loc=%s\n", (unsigned long)tid, cond_id, loc);
}

void __concurrent_memory_read(pthread_t tid, void* addr, const char* loc) {
    printf("[READ] tid=%lu, addr=%p, loc=%s\n", (unsigned long)tid, addr, loc);
}

void __concurrent_memory_write(pthread_t tid, void* addr, const char* loc) {
    printf("[WRITE] tid=%lu, addr=%p, loc=%s\n", (unsigned long)tid, addr, loc);
}
