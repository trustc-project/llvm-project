#include "pattern_runtime.h"

/* VC operations */
static void vc_zero(PatternVectorClock* vc) {
    memset(vc->clocks, 0, sizeof(vc->clocks));
}

static void vc_copy(PatternVectorClock* dst, const PatternVectorClock* src) {
    memcpy(dst, src, sizeof(PatternVectorClock));
}

static void vc_merge(PatternVectorClock* dst, const PatternVectorClock* src) {
    for (int i = 0; i < PATTERN_MAX_THREADS; i++) {
        if (src->clocks[i] > dst->clocks[i])
            dst->clocks[i] = src->clocks[i];
    }
}

static void vc_increment(PatternVectorClock* vc, int tid) {
    vc->clocks[tid]++;
}

/* Returns 1 if vc1 happens-before vc2 (vc1 <= vc2, vc1 != vc2) */
static int vc_happens_before(const PatternVectorClock* vc1, const PatternVectorClock* vc2) {
    int some_lt = 0;
    for (int i = 0; i < PATTERN_MAX_THREADS; i++) {
        if (vc1->clocks[i] > vc2->clocks[i]) return 0;
        if (vc1->clocks[i] < vc2->clocks[i]) some_lt = 1;
    }
    return some_lt;
}

/* Get or create thread index */
int pattern_get_thread_index(PatternMonitor* mon, pthread_t tid) {
    for (int i = 0; i < mon->thread_count; i++) {
        if (pthread_equal(mon->thread_ids[i], tid)) return i;
    }
    if (mon->thread_count >= PATTERN_MAX_THREADS) return -1;
    int idx = mon->thread_count++;
    mon->thread_ids[idx] = tid;
    vc_zero(&mon->thread_vcs[idx]);
    return idx;
}

/* Get or create lock VC */
static PatternVectorClock* get_lock_vc(PatternMonitor* mon, void* lock_addr) {
    for (int i = 0; i < mon->lock_count; i++) {
        if (mon->lock_keys[i] == lock_addr) return &mon->lock_vcs[i];
    }
    if (mon->lock_count >= PATTERN_MAX_LOCKS) return NULL;
    int idx = mon->lock_count++;
    mon->lock_keys[idx] = lock_addr;
    vc_zero(&mon->lock_vcs[idx]);
    return &mon->lock_vcs[idx];
}

/* Get or create variable VC */
static PatternVectorClock* get_var_vc(PatternMonitor* mon, void* addr) {
    for (int i = 0; i < mon->var_count; i++) {
        if (mon->var_keys[i] == addr) return &mon->var_vcs[i];
    }
    if (mon->var_count >= PATTERN_MAX_VARS) return NULL;
    int idx = mon->var_count++;
    mon->var_keys[idx] = addr;
    vc_zero(&mon->var_vcs[idx]);
    return &mon->var_vcs[idx];
}

/* Add a new candidate or return existing slot for position 0 */
static PatternCandidate* add_candidate(PatternMonitor* mon) {
    if (mon->candidate_count >= PATTERN_MAX_CANDIDATES) return NULL;
    int idx = mon->candidate_count++;
    PatternCandidate* c = &mon->candidates[idx];
    c->matched_pos = 0;
    return c;
}

/* Initialize the pattern monitor */
void pattern_monitor_init(PatternMonitor* mon, int pattern_len, int* pattern_events,
                          const char** event_names, int event_count) {
    memset(mon, 0, sizeof(PatternMonitor));
    mon->pattern_len = pattern_len;
    memcpy(mon->pattern_events, pattern_events, sizeof(int) * pattern_len);
    mon->event_names = event_names;
    mon->event_count = event_count;
}

/*
 * Core PATTERNTRACK event handler with fixes:
 *
 * Fix #5: Single global candidate list (no per-thread state).
 * Fix #3: Multiple candidates per pattern position (not just one).
 * Fix #4: Address consistency check across matched positions.
 * Strict independence: Only allow concurrent (HB-independent) events
 *         to match pattern positions. Reject both forward and reverse
 *         HB to ensure soundness for data-race detection.
 *
 * VC categories:
 *   0 = generic : only thread VC increment
 *   1 = lock    : merge with lock VC (captures last unlock HB)
 *   2 = unlock  : publish thread VC to lock (next lock will see it)
 *   3 = read    : merge with variable write VC (reads-from dependency)
 *   4 = write   : NO pre-merge, publish to variable VC after increment
 */
void pattern_event_full(PatternMonitor* mon, int event_type, void* addr, int category) {
    pthread_t tid = pthread_self();
    int t = pattern_get_thread_index(mon, tid);
    if (t < 0) return;

    PatternVectorClock* tvc = &mon->thread_vcs[t];

    /* Step 1: Build event VC from thread VC + category-specific merge */
    PatternVectorClock event_vc;
    vc_copy(&event_vc, tvc);

    /* Pre-increment merge: acquire information from shared state */
    switch (category) {
    case 1: /* lock: merge with lock VC to capture lock ordering */
        if (addr != NULL) {
            PatternVectorClock* lock_vc = get_lock_vc(mon, addr);
            if (lock_vc) vc_merge(&event_vc, lock_vc);
        }
        break;
    case 3: /* read: merge with variable write VC */
        if (addr != NULL) {
            PatternVectorClock* var_vc = get_var_vc(mon, addr);
            if (var_vc) vc_merge(&event_vc, var_vc);
        }
        break;
    case 4: /* write: NO pre-merge — write-write on same variable is independent.
               Only publish after increment so reads can see this write. */
        break;
    default: /* unlock(2) and generic(0): no pre-merge */
        break;
    }

    /* Increment thread's own clock */
    vc_increment(&event_vc, t);

    /* Post-increment: publish thread's VC to shared state */
    switch (category) {
    case 2: /* unlock: publish thread VC to lock */
        if (addr != NULL) {
            PatternVectorClock* lock_vc = get_lock_vc(mon, addr);
            if (lock_vc) vc_copy(lock_vc, &event_vc);
        }
        break;
    case 4: /* write: publish thread VC to variable */
        if (addr != NULL) {
            PatternVectorClock* var_vc = get_var_vc(mon, addr);
            if (var_vc) vc_copy(var_vc, &event_vc);
        }
        break;
    default: /* lock(1), read(3), generic(0): no post-publish */
        break;
    }

    /* Commit event VC to thread */
    vc_copy(tvc, &event_vc);

    /* Step 2: Predictive pattern matching with multiple candidates.
     *
     * For each existing candidate, try to advance it with this event.
     * Also start new candidates when this event matches position 0.
     *
     * We iterate from high index to low so new candidates added during
     * this loop don't get processed again in the same event.
     */
    int old_count = mon->candidate_count;

    for (int ci = old_count - 1; ci >= 0; ci--) {
        PatternCandidate* c = &mon->candidates[ci];

        if (c->matched_pos >= mon->pattern_len) continue;

        int next_pos = c->matched_pos;
        int next_event = mon->pattern_events[next_pos];

        if (next_event != event_type) continue;

        /* Fix #4: Address consistency — all positions must share the same address */
        if (next_pos > 0 && c->matched_addrs[0] != addr) continue;

        /* Independence check — reject if events are NOT concurrent.
         * For predictive monitoring (reordering-based), only concurrent
         * (independent) events can be reordered to match the pattern.
         * If either prev_vc HB event_vc or event_vc HB prev_vc, the
         * events are ordered and cannot participate in a predictive match.
         * Reject both forward HB and reverse HB. */
        if (next_pos > 0) {
            PatternVectorClock* prev_vc = &c->matched_vcs[next_pos - 1];
            if (vc_happens_before(&event_vc, prev_vc) ||
                vc_happens_before(prev_vc, &event_vc))
                continue;
        }

        /* Can advance: either extend existing candidate (if it won't be
         * extended by a later candidate) or create a new one.
         *
         * Optimization: if this is the last candidate and its matched_pos
         * is 0 (i.e., it's just a fresh start), we can extend in place.
         * Otherwise, create a new candidate to preserve the original
         * for other possible advancements.
         */
        int should_create_new = 0;
        if (next_pos > 0) {
            /* This candidate has partial progress — create a copy so
             * other events can still try to advance the original. */
            should_create_new = 1;
        }

        if (should_create_new && mon->candidate_count >= PATTERN_MAX_CANDIDATES) {
            /* No room for new candidate, skip this advancement.
             * Could also evict the oldest candidate as a fallback. */
            continue;
        }

        PatternCandidate* target;
        if (should_create_new) {
            /* Fork: copy current candidate to a new slot and advance the copy */
            target = &mon->candidates[mon->candidate_count];
            *target = *c; /* struct copy */
            mon->candidate_count++;
        } else {
            /* Extend in-place (position 0 match) */
            target = c;
        }

        vc_copy(&target->matched_vcs[next_pos], &event_vc);
        target->matched_addrs[next_pos] = addr;
        target->matched_types[next_pos] = event_type;
        target->matched_pos++;

        /* Check if pattern is fully matched */
        if (target->matched_pos >= mon->pattern_len) {
            mon->violation_detected = 1;
            pattern_report(mon);
        }
    }

    /* Try to start a new candidate if this event matches position 0 */
    if (mon->pattern_events[0] == event_type) {
        PatternCandidate* c = add_candidate(mon);
        if (c) {
            vc_copy(&c->matched_vcs[0], &event_vc);
            c->matched_addrs[0] = addr;
            c->matched_types[0] = event_type;
            c->matched_pos = 1;

            if (c->matched_pos >= mon->pattern_len) {
                mon->violation_detected = 1;
                pattern_report(mon);
            }
        }
    }
}

/* Backward-compatible wrapper: treats all events as generic (category 0) */
void pattern_event(PatternMonitor* mon, int event_type, void* addr) {
    pattern_event_full(mon, event_type, addr, 0);
}

/* Report pattern violation */
void pattern_report(PatternMonitor* mon) {
    fprintf(stderr, "\n========================================\n");
    fprintf(stderr, "PATTERN VIOLATION DETECTED!\n");
    fprintf(stderr, "Pattern: ");
    for (int i = 0; i < mon->pattern_len; i++) {
        if (i > 0) fprintf(stderr, " -> ");
        if (mon->event_names && mon->pattern_events[i] < mon->event_count) {
            fprintf(stderr, "%s", mon->event_names[mon->pattern_events[i]]);
        } else {
            fprintf(stderr, "e%d", mon->pattern_events[i]);
        }
    }
    fprintf(stderr, "\n");
    for (int ci = 0; ci < mon->candidate_count; ci++) {
        PatternCandidate* c = &mon->candidates[ci];
        if (c->matched_pos >= mon->pattern_len) {
            fprintf(stderr, "Candidate %d matched full pattern:\n", ci);
            for (int j = 0; j < c->matched_pos; j++) {
                fprintf(stderr, "  Step %d: event_type=%d addr=%p\n",
                    j, c->matched_types[j], c->matched_addrs[j]);
            }
        }
    }
    fprintf(stderr, "========================================\n");
}
