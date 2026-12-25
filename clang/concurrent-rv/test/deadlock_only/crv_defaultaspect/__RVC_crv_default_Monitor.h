#include <stdio.h>

#include <unistd.h>
#include <pthread.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdbool.h>
#ifdef __cplusplus
#include <unordered_map>
#include <cstring>
#include <map>
#include <vector>
#include <iostream>
#include <fstream>
#include <vector>
#include <set>
#include <mutex>
#include <condition_variable>
#include <thread>
#endif
#ifdef __cplusplus
extern "C" {
#endif
void __rvc_pattern_init(void);
int __rvc_pattern_get_thread_index(pthread_t tid);
void __rvc_pattern_event(int event_type, void* addr, char* loc);
void __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc);
void __rvc_pattern_report(void);
void __rvc_concurrent_init(pthread_t tid);
void
__RVC_crv_default_lock(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_unlock(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_read(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_write(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_signal(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_wait(pthread_t tid, void* addr, void* mutex_addr, char* loc);
void
__RVC_crv_default_thread_create(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_thread_join(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_atomic_rmw(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_atomic_lock(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_acquire(pthread_t tid, void* addr, char* loc);
void
__RVC_crv_default_mem_alloc(pthread_t tid, void* base, unsigned long size);

#ifdef __cplusplus
}
#endif
