#ifndef PATTERN_RUNTIME_H
#define PATTERN_RUNTIME_H

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PATTERN_MAX_THREADS 64
#define PATTERN_MAX_LOCKS 256
#define PATTERN_MAX_VARS 1024
#define PATTERN_MAX_LEN 32
#define PATTERN_MAX_CANDIDATES 64

/* Vector Clock */
typedef struct {
    int clocks[PATTERN_MAX_THREADS];
} PatternVectorClock;

/* A single partial match candidate for the pattern */
typedef struct {
    int matched_pos;                              /* how many positions matched (0..pattern_len) */
    PatternVectorClock matched_vcs[PATTERN_MAX_LEN]; /* VC snapshot at each matched position */
    void* matched_addrs[PATTERN_MAX_LEN];         /* address at each matched position */
    int matched_types[PATTERN_MAX_LEN];           /* event type at each matched position */
} PatternCandidate;

/* Global Pattern Monitor */
typedef struct {
    int pattern_len;
    int pattern_events[PATTERN_MAX_LEN]; /* pattern event type array */
    PatternVectorClock thread_vcs[PATTERN_MAX_THREADS]; /* per-thread current VC */
    /* Global candidate matches (replaces per-thread states) */
    PatternCandidate candidates[PATTERN_MAX_CANDIDATES];
    int candidate_count;
    /* Lock variable clock: lock_addr -> VC */
    void* lock_keys[PATTERN_MAX_LOCKS];
    PatternVectorClock lock_vcs[PATTERN_MAX_LOCKS];
    int lock_count;
    /* Variable write clock: addr -> VC */
    void* var_keys[PATTERN_MAX_VARS];
    PatternVectorClock var_vcs[PATTERN_MAX_VARS];
    int var_count;
    /* Thread ID tracking */
    pthread_t thread_ids[PATTERN_MAX_THREADS];
    int thread_count;
    int violation_detected;
    /* Event names for reporting */
    const char** event_names;
    int event_count;
} PatternMonitor;

/* API */
void pattern_monitor_init(PatternMonitor* mon, int pattern_len, int* pattern_events,
                          const char** event_names, int event_count);
void pattern_event(PatternMonitor* mon, int event_type, void* addr);
void pattern_event_full(PatternMonitor* mon, int event_type, void* addr, int category);
void pattern_report(PatternMonitor* mon);

/*
 * Event VC categories for pattern_event_full():
 *   0 = generic (thread VC only, no cross-thread dependency)
 *   1 = lock    (merge with lock VC before, captures last unlock HB)
 *   2 = unlock  (publish thread VC to lock after, establishes HB for next lock)
 *   3 = read    (merge with variable write VC, captures reads-from dependency)
 *   4 = write   (publish thread VC to variable after, NO pre-merge)
 */
#define PATTERN_VC_GENERIC 0
#define PATTERN_VC_LOCK    1
#define PATTERN_VC_UNLOCK  2
#define PATTERN_VC_READ    3
#define PATTERN_VC_WRITE   4
int pattern_get_thread_index(PatternMonitor* mon, pthread_t tid);

#ifdef __cplusplus
}
#endif

#endif
