#include <assert.h>
#include"__RVC_uaf_Monitor.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <deque>
#include <tuple>
#include <set>
#include <map>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <thread>
#include <algorithm>
#include <iostream>
#include <utility>
#include <cstdint>
#include <string>
// Event type enumeration (built-in lock/unlock/read/write + user events)
enum {
    RVC_EVENT_LOCK = 0,
    RVC_EVENT_UNLOCK = 1,
    RVC_EVENT_READ = 2,
    RVC_EVENT_WRITE = 3,
    RVC_EVENT_SIGNAL = 4,
    RVC_EVENT_WAIT = 5,
    RVC_EVENT_THREAD_CREATE = 6,
    RVC_EVENT_THREAD_JOIN = 7,
    RVC_EVENT_MALLOC = 8,
    RVC_EVENT_FREE = 9,
    RVC_EVENT_DREF = 10,
    RVC_EVENT_A = 11
};

//------ Resource: a lock or a condition-variable signal ------
 enum ResourceType { RES_LOCK = 0, RES_SIGNAL = 1 } ;
 enum AccessType { ACCESS_READ = 0, ACCESS_WRITE = 1 };

// VC category: how each event type updates vector clocks
// 0=generic (thread VC only), 1=lock, 2=unlock, 3=read, 4=write
static int __rvc_event_vc_category[] = {
    1,  /* lock */
    2,  /* unlock */
    3,  /* read */
    4,  /* write */
    2,  /* signal */
    1,  /* wait */
    0,  /* thread_create */
    0,  /* thread_join */
    0,  /* malloc */
    0,  /* free */
    0,  /* dref */
    0,  /* A */
};

#define RVC_MAX_THREADS 64
#define RVC_PATTERN_LEN 3
#define RVC_MAX_CANDIDATES 64
#define RVC_MAX_ADDR_SLOTS 256
#define RVC_MAX_EVENTS 1024

// Vector Clock
typedef struct {
    int clocks[RVC_MAX_THREADS];
} RVC_VectorClock;

// Deadlock struct
struct DeadVC {
    std::vector<unsigned> clock;
    DeadVC() = default;
    explicit DeadVC(int n) : clock(n, 0) {}
    int size() const { return (int)clock.size(); }
    void resize(int n) { if ((int)clock.size() < n) clock.resize(n, 0); }
    unsigned&       operator[](int i)       { return clock[i]; }
    const unsigned& operator[](int i) const { return clock[i]; }
    void join(const DeadVC& other) {
        int n = std::max(size(), other.size());
        const_cast<DeadVC*>(this)->resize(n);
        const_cast<DeadVC&>(other).resize(n);
        for (int i = 0; i < n; i++) if (other[i] > clock[i]) clock[i] = other[i];
    }
    bool leq(const DeadVC& other) const {
        int n = std::max(size(), other.size());
        const_cast<DeadVC*>(this)->resize(n);
        const_cast<DeadVC&>(other).resize(n);
        for (int i = 0; i < n; i++) if (clock[i] > other[i]) return false;
        return true;
    }
};

// [acq_id,acq_VC,if_rel,rel_VC] 线程 t 在锁 l 上的某次 acquire
struct SPD_CSEntry {
    uint64_t    gen;
    DeadVC C_acq;
    bool        has_rel;
    DeadVC C_rel;
};

// [VC_pre,acq_VC,acq_id] 线程 t 持 l_held 获取 l_acq 的某次 acquire
struct SPD_AcqEntry {
    DeadVC C_pred;
    DeadVC C_acq;
    uint64_t    gen;
};

// size-2 pattern: ⟨u, l', t, l⟩ — t 持 l' 获 l; 配对 u 持 l 获 l'
using SPD_Pattern4 = std::tuple<int, void*, int, void*>;
// ----全局锁 + 原子(放 struct 前, 让成员函数 get_I 能引用 g_spd_next_tid)----
std::atomic<int> g_spd_next_tid{0};   // 下一个 idx = 当前线程总数(VC 维度)
// SPDOnlineState
struct SPDOnlineState {
    std::unordered_map<unsigned long, int> tid_map;   // pthread_t -> idx (g_spd_tid_mtx)
    std::map<int, DeadVC>          C;      // idx -> 当前 VC  (g_spd_mtx)
    std::map<int, std::set<void*>>      held;   // idx -> 持锁集   (g_spd_mtx)
    std::unordered_map<void*, DeadVC> LW;  //记录对于变量最后写的VC
    std::unordered_map<void*, uint64_t>    gcnt;
    uint64_t gen = 0;
    std::map<std::pair<int,void*>,        std::deque<SPD_CSEntry>>  cshist; //[[thread, lock_l],[acq_id,acq_VC,if_rel,rel_VC]]
    std::map<std::tuple<int,void*,void*>, std::deque<SPD_AcqEntry>> acqhist;//[[thread,lock_l,l_held],[VC_pre,acq_VC,acq_id]]
    std::set<void*> all_locks;
    std::map<SPD_Pattern4, DeadVC> I;
    std::map<SPD_Pattern4, size_t>      acq_ptr;
    std::set<std::pair<uint64_t,uint64_t>> reported;
    DeadVC get_I(const SPD_Pattern4& p) const {
        auto it = I.find(p);
        return (it != I.end()) ? it->second : DeadVC(g_spd_next_tid.load());
    }
};
struct SPD_CheckRes { bool deadlock; DeadVC I; uint64_t paired_gen; };
// Epoch
struct Epoch {
    unsigned time;
    int      tid;
    Epoch() : time(0), tid(-1) {}
    Epoch(unsigned t, int id) : time(t), tid(id) {}
    bool isEmpty() const { return tid == -1; }
    bool operator==(const Epoch& o) const {
        return time == o.time && tid == o.tid;
    }
    bool operator!=(const Epoch& o) const { return !(*this == o); }
};

// Vector Clock
struct  VectorClock{
    std::vector<unsigned> clock;
    VectorClock() = default;
    explicit VectorClock(int n) : clock(n, 0) {}
    int size() const { return (int)clock.size(); }
    void resize(int n) { if ((int)clock.size() < n) clock.resize(n, 0); }
    unsigned& operator[](int i) { return clock[i]; }
    const unsigned& operator[](int i) const { return clock[i]; }
    void print(){
        printf("[");
        for (int i = 0; i < size(); i++) {
            printf("%d ", clock[i]);
        }
        printf("]\n");
    }
    void join(const VectorClock& other) {
        int n = std::max(size(), other.size());
        const_cast<VectorClock&>(other).resize(n);
        for (int i = 0; i < n; i++) {
            if (other[i] > clock[i]) clock[i] = other[i];
        }
    }
    bool leq(const VectorClock& other) const {
        int n = std::max(size(), other.size());
        const_cast<VectorClock*>(this)->resize(n);
        const_cast<VectorClock&>(other).resize(n);
        for (int i = 0; i < n; i++) {
            if (clock[i] > other[i]) return false;
        }
        return true;
    }
    bool epochHB(const Epoch& e) const {
        if (e.isEmpty()) return true;  /* empty epoch is always HB-before */
        if (e.tid >= size()) return false;
        return clock[e.tid] >= e.time;
    }
};

// Per-variable metadata
struct  VarMeta{
    Epoch W;
    Epoch R_epoch;
    VectorClock R_vc;
    bool read_is_vc;
    VarMeta() : read_is_vc(false) {}
};

// Per-lock metadata
struct  LockMeta{
    VectorClock vc;
};

/* ------ Per-thread state ------ */
struct  ThreadStateRac{
    int tid;
    VectorClock vc;
    pthread_t ptid;
};

// A single partial match candidate
typedef struct {
    int matched_pos;
    RVC_VectorClock matched_vcs[RVC_PATTERN_LEN];
    void* matched_addrs[RVC_PATTERN_LEN];
    int matched_types[RVC_PATTERN_LEN];
    char* matched_locs[RVC_PATTERN_LEN];
} RVC_Candidate;

// Event log entry for backward matching
typedef struct {
    int event_type;
    void* addr;
    RVC_VectorClock vc;
    char* loc;
} RVC_EventLogEntry;

// Global Pattern Monitor
typedef struct {
    int pattern_events[RVC_PATTERN_LEN];
    RVC_VectorClock thread_vcs[RVC_MAX_THREADS];
    RVC_Candidate candidates[RVC_MAX_CANDIDATES];
    int candidate_count;
    void* lock_keys[RVC_MAX_ADDR_SLOTS];
    RVC_VectorClock lock_vcs[RVC_MAX_ADDR_SLOTS];
    int lock_count;
    void* var_keys[RVC_MAX_ADDR_SLOTS];
    RVC_VectorClock var_vcs[RVC_MAX_ADDR_SLOTS];
    int var_count;
    pthread_t thread_ids[RVC_MAX_THREADS];
    int thread_count;
    int violation_detected;
    // Event log for backward matching
    RVC_EventLogEntry event_log[RVC_MAX_EVENTS];
    int event_log_count;
    // Thread create HB transfer
    pthread_t created_thread_ids[RVC_MAX_THREADS];
    RVC_VectorClock created_thread_vcs[RVC_MAX_THREADS];
    int created_count;
} RVC_PatternMonitor;

static RVC_PatternMonitor __rvc_pattern_monitor;
static int __rvc_pattern_initialized = 0;

static int __rvc_pattern_events[RVC_PATTERN_LEN] = {8, 9, 10};

// *** deadlock global state
static std::mutex       g_spd_tid_mtx;
static std::mutex       g_spd_mtx;
static SPDOnlineState g_spd;
//*** RaceHB global state
static std::mutex g_tid_mtx;       /* protects tid assignment */
static int g_next_tid = 0;         /* next available thread index */
static int g_num_threads = 0;      /* current total thread count */
static std::mutex g_ts_map_mtx;
static std::unordered_map<unsigned long, ThreadStateRac*> g_ts_map;
static std::mutex g_var_mtx;
static std::unordered_map<void*, VarMeta> g_var_meta;
static std::mutex g_lock_mtx;
static std::unordered_map<void*, LockMeta> g_lock_meta;
static std::mutex g_report_mtx;
static std::set<std::tuple<void*, int, std::string>> g_reported;
extern "C" int __crv_enable_deadlock = 0;
extern "C" int __crv_enable_datarace = 0;
extern "C" void __RVC_set_deadlock(pthread_t tid) { (void)tid; __crv_enable_deadlock = 1; }
extern "C" void __RVC_set_datarace(pthread_t tid) { (void)tid; __crv_enable_datarace = 1; }


int __RVC_uaf_violation = 0;

void
__RVC_uaf_reset(void)
{
  __rvc_pattern_init();
}


// Vector Clock operations
static void rvc_vc_zero(RVC_VectorClock* vc) {
    memset(vc->clocks, 0, sizeof(vc->clocks));
}

static void rvc_vc_copy(RVC_VectorClock* dst, const RVC_VectorClock* src) {
    memcpy(dst, src, sizeof(RVC_VectorClock));
}

static void rvc_vc_merge(RVC_VectorClock* dst, const RVC_VectorClock* src) {
    for (int i = 0; i < RVC_MAX_THREADS; i++) {
        if (src->clocks[i] > dst->clocks[i])
            dst->clocks[i] = src->clocks[i];
    }
}

static void rvc_vc_increment(RVC_VectorClock* vc, int tid) {
    vc->clocks[tid]++;
}

// Returns 1 if vc1 happens-before vc2 (vc1 < vc2)
static int rvc_vc_happens_before(const RVC_VectorClock* vc1, const RVC_VectorClock* vc2) {
    int some_lt = 0;
    for (int i = 0; i < RVC_MAX_THREADS; i++) {
        if (vc1->clocks[i] > vc2->clocks[i]) return 0;
        if (vc1->clocks[i] < vc2->clocks[i]) some_lt = 1;
    }
    return some_lt;
}

int __rvc_pattern_get_thread_index(pthread_t tid) {
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    for (int i = 0; i < mon->thread_count; i++) {
        if (pthread_equal(mon->thread_ids[i], tid)) return i;
    }
    if (mon->thread_count >= RVC_MAX_THREADS) return -1;
    int idx = mon->thread_count++;
    mon->thread_ids[idx] = tid;
    rvc_vc_zero(&mon->thread_vcs[idx]);
    for (int i = 0; i < mon->created_count; i++) {
        if (pthread_equal(mon->created_thread_ids[i], tid)) {
            rvc_vc_merge(&mon->thread_vcs[idx], &mon->created_thread_vcs[i]);
            break;
        }
    }
    return idx;
}

static RVC_VectorClock* rvc_get_lock_vc(void* lock_addr) {
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    for (int i = 0; i < mon->lock_count; i++) {
        if (mon->lock_keys[i] == lock_addr) return &mon->lock_vcs[i];
    }
    if (mon->lock_count >= RVC_MAX_ADDR_SLOTS) return NULL;
    int idx = mon->lock_count++;
    mon->lock_keys[idx] = lock_addr;
    rvc_vc_zero(&mon->lock_vcs[idx]);
    return &mon->lock_vcs[idx];
}

static RVC_VectorClock* rvc_get_var_vc(void* addr) {
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    for (int i = 0; i < mon->var_count; i++) {
        if (mon->var_keys[i] == addr) return &mon->var_vcs[i];
    }
    if (mon->var_count >= RVC_MAX_ADDR_SLOTS) return NULL;
    int idx = mon->var_count++;
    mon->var_keys[idx] = addr;
    rvc_vc_zero(&mon->var_vcs[idx]);
    return &mon->var_vcs[idx];
}

void __rvc_pattern_init(void) {
    if (__rvc_pattern_initialized) return;
    __rvc_pattern_initialized = 1;
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    memset(mon, 0, sizeof(RVC_PatternMonitor));
    memcpy(mon->pattern_events, __rvc_pattern_events, sizeof(int) * RVC_PATTERN_LEN);
}

void __RVC_RaceHB_parentinit(pthread_t parent_tid);
void __RVC_SPD_init(pthread_t main_tid);
void __rvc_concurrent_init(pthread_t tid) {
    (void)tid;
    printf("[RVC] Concurrent monitoring initialized (main tid=%lu).\n", (unsigned long)tid);
    __RVC_SPD_init(tid);
    __RVC_RaceHB_parentinit(tid);
    __rvc_pattern_init();
}

static void __rvc_backward_fill(RVC_PatternMonitor* mon,
                                int* chosen, RVC_VectorClock** pos_vcs,
                                int pos, void* addr, char* loc,
                                RVC_VectorClock* event_vc, int cur_log_idx) {
    if (mon->violation_detected) return;
    while (pos < RVC_PATTERN_LEN && chosen[pos] >= 0) pos++;
    if (pos >= RVC_PATTERN_LEN) {
        for (int k = 1; k < RVC_PATTERN_LEN; k++) {
            if (rvc_vc_happens_before(pos_vcs[k], pos_vcs[k-1])) return;
        }
        mon->violation_detected = 1;
        printf("Pattern matched events (predictive):\n");
        printf("  malloc at loc=%s\n", mon->event_log[chosen[0]].loc);
        printf("  free at loc=%s\n", mon->event_log[chosen[1]].loc);
        printf("  dref at loc=%s\n", mon->event_log[chosen[2]].loc);
        char* loc = mon->event_log[chosen[RVC_PATTERN_LEN - 1]].loc;
        (void)loc;
        {
        		printf("[UAF] Use-After-Free detected! malloc -> free -> dref at loc=%s\n", loc);
        		__RVC_uaf_reset();
        	}
        return;
    }
    for (int i = 0; i < cur_log_idx && !mon->violation_detected; i++) {
        int used = 0;
        for (int k = 0; k < RVC_PATTERN_LEN; k++) {
            if (chosen[k] == i) { used = 1; break; }
        }
        if (used) continue;
        if (mon->event_log[i].event_type != mon->pattern_events[pos]) continue;
        if (mon->event_log[i].addr != addr) continue;
        chosen[pos] = i;
        pos_vcs[pos] = &mon->event_log[i].vc;
        __rvc_backward_fill(mon, chosen, pos_vcs, pos + 1, addr, loc, event_vc, cur_log_idx);
    }
    chosen[pos] = -1;
}

static void __rvc_backward_check(RVC_PatternMonitor* mon,
                                 int event_type, void* addr, char* loc,
                                 RVC_VectorClock* event_vc) {
    if (mon->violation_detected || mon->event_log_count == 0) return;
    int cur_log_idx = mon->event_log_count - 1;
    int chosen[RVC_PATTERN_LEN];
    RVC_VectorClock* pos_vcs[RVC_PATTERN_LEN];
    for (int trigger = 0; trigger < RVC_PATTERN_LEN && !mon->violation_detected; trigger++) {
        if (mon->pattern_events[trigger] != event_type) continue;
        memset(chosen, -1, sizeof(chosen));
        chosen[trigger] = cur_log_idx;
        pos_vcs[trigger] = event_vc;
        __rvc_backward_fill(mon, chosen, pos_vcs, 0, addr, loc, event_vc, cur_log_idx);
    }
}

void __rvc_pattern_event(int event_type, void* addr, char* loc) {
    if (!__rvc_pattern_initialized) __rvc_pattern_init();
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    pthread_t tid = pthread_self();
    int t = __rvc_pattern_get_thread_index(tid);
    if (t < 0) return;

    RVC_VectorClock* tvc = &mon->thread_vcs[t];
    int category = (event_type < (int)(sizeof(__rvc_event_vc_category)/sizeof(int)))
                  ? __rvc_event_vc_category[event_type] : 0;

    RVC_VectorClock event_vc;
    rvc_vc_copy(&event_vc, tvc);

    switch (category) {
    case 1:
        if (addr != NULL) {
            RVC_VectorClock* lock_vc = rvc_get_lock_vc(addr);
            if (lock_vc) rvc_vc_merge(&event_vc, lock_vc);
        }
        break;
    case 3:
        if (addr != NULL) {
            RVC_VectorClock* var_vc = rvc_get_var_vc(addr);
            if (var_vc) rvc_vc_merge(&event_vc, var_vc);
        }
        break;
    case 4: break;
    default: break;
    }

    rvc_vc_increment(&event_vc, t);

    switch (category) {
    case 2:
        if (addr != NULL) {
            RVC_VectorClock* lock_vc = rvc_get_lock_vc(addr);
            if (lock_vc) rvc_vc_copy(lock_vc, &event_vc);
        }
        break;
    case 4:
        if (addr != NULL) {
            RVC_VectorClock* var_vc = rvc_get_var_vc(addr);
            if (var_vc) rvc_vc_copy(var_vc, &event_vc);
        }
        break;
    default: break;
    }

    rvc_vc_copy(tvc, &event_vc);

    int old_count = mon->candidate_count;

    for (int ci = old_count - 1; ci >= 0; ci--) {
        RVC_Candidate* c = &mon->candidates[ci];
        if (c->matched_pos >= RVC_PATTERN_LEN) continue;

        int next_pos = c->matched_pos;
        int next_event = mon->pattern_events[next_pos];
        if (next_event != event_type) continue;

        if (next_pos > 0 && c->matched_addrs[0] != addr) continue;

        if (next_pos > 0) {
            RVC_VectorClock* prev_vc = &c->matched_vcs[next_pos - 1];
            if (rvc_vc_happens_before(&event_vc, prev_vc))
                continue;
        }

        int should_create_new = (next_pos > 0);
        if (should_create_new && mon->candidate_count >= RVC_MAX_CANDIDATES)
            continue;

        RVC_Candidate* target;
        if (should_create_new) {
            target = &mon->candidates[mon->candidate_count];
            *target = *c;
            mon->candidate_count++;
        } else {
            target = c;
        }

        rvc_vc_copy(&target->matched_vcs[next_pos], &event_vc);
        target->matched_addrs[next_pos] = addr;
        target->matched_types[next_pos] = event_type;
        target->matched_locs[next_pos] = loc;
        target->matched_pos++;

        if (target->matched_pos >= RVC_PATTERN_LEN) {
            mon->violation_detected = 1;
            __rvc_pattern_report();
        }
    }

    if (mon->pattern_events[0] == event_type) {
        if (mon->candidate_count < RVC_MAX_CANDIDATES) {
            RVC_Candidate* c = &mon->candidates[mon->candidate_count++];
            c->matched_pos = 0;
            rvc_vc_copy(&c->matched_vcs[0], &event_vc);
            c->matched_addrs[0] = addr;
            c->matched_types[0] = event_type;
            c->matched_locs[0] = loc;
            c->matched_pos = 1;

            if (c->matched_pos >= RVC_PATTERN_LEN) {
                mon->violation_detected = 1;
                __rvc_pattern_report();
            }
        }
    }

    // Event logging for POPL24 predictive matching
    if (mon->event_log_count < RVC_MAX_EVENTS) {
        RVC_EventLogEntry* entry = &mon->event_log[mon->event_log_count];
        entry->event_type = event_type;
        entry->addr = addr;
        rvc_vc_copy(&entry->vc, &event_vc);
        entry->loc = loc;
        mon->event_log_count++;
    }

    __rvc_backward_check(mon, event_type, addr, loc, &event_vc);
}

   // --- 线程查询 ---
int spd_ensure_registered(pthread_t pt) {
    unsigned long key = (unsigned long)pt;
    while (true) {
        {
            std::lock_guard<std::mutex> lk(g_spd_tid_mtx);
            auto it = g_spd.tid_map.find(key);
            if (it != g_spd.tid_map.end()) return it->second;
        }
        std::this_thread::yield();
    }

}

DeadVC spd_comp_closure_locked(DeadVC T) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (void* lock : g_spd.all_locks) {
            std::vector<std::pair<int, const SPD_CSEntry*>> found;
            for (int t = 0; t < g_spd_next_tid.load(); ++t) {
                auto it = g_spd.cshist.find(std::make_pair(t, lock));
                if (it == g_spd.cshist.end()) continue;
                const SPD_CSEntry* last = nullptr;
                for (const auto& e : it->second) {
                    if (e.C_acq.leq(T)) last = &e; else break;
                }
                if (last) found.emplace_back(t, last);
            }
            if (found.empty()) continue;
            const SPD_CSEntry* e_star = nullptr;
            uint64_t maxg = 0;
            for (auto& pr : found)
                if (!e_star || pr.second->gen > maxg) { e_star = pr.second; maxg = pr.second->gen; }
            for (auto& pr : found) {
                if (pr.second == e_star || !pr.second->has_rel) continue;
                std::vector<unsigned> old = T.clock;
                T.join(pr.second->C_rel);
                if (T.clock != old) changed = true;
            }
        }
    }
    return T;
}

SPD_CheckRes spd_check_locked(int u, void* lp, int t, void* l, DeadVC I_in) {
    SPD_Pattern4 pat{u, lp, t, l};
    auto it = g_spd.acqhist.find(std::make_tuple(u, lp, l));
    if (it == g_spd.acqhist.end()) return {false, std::move(I_in), 0};
    auto& q = it->second;
    size_t& ptr = g_spd.acq_ptr[pat];
    while (ptr < q.size()) {
        const SPD_AcqEntry& e = q[ptr];
        I_in.join(e.C_pred);
        I_in = spd_comp_closure_locked(std::move(I_in));
        if (!e.C_acq.leq(I_in))
            return {true, std::move(I_in), e.gen};
        ++ptr;
    }
    return {false, std::move(I_in), 0};
}

void spd_print_deadlock(int ta, void* la, int tb, void* lb, const char* loc) {
    printf("======================================\n");
    printf("[SPDOnline] SYNC-PRESERVING DEADLOCK PREDICTED (size-2)\n");
    printf("  Thread %d waits for lock %p\n", ta, la);
    printf("  Thread %d waits for lock %p\n", tb, lb);
    if (loc) printf("  observed at %s\n", loc);
    printf("======================================\n");
    fflush(stdout);
}

void __RVC_SPD_init(pthread_t main_tid) {
    unsigned long key = (unsigned long)main_tid;
    int idx;
    {
        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);
        if (g_spd.tid_map.count(key)) return;        // 已注册
        idx = g_spd_next_tid.fetch_add(1);
        g_spd.tid_map[key] = idx;
    }
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    g_spd.C[idx] = DeadVC(g_spd_next_tid.load());
    g_spd.held[idx];
}

void __RVC_SPD_lock(pthread_t tid, void* l, char* loc) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[t].resize(n);
    // Idempotency guard: in concurrent mode pthread_mutex_lock is wrapped twice
    // (built-in sync instrumentation + the user 'lock' event pointcut), so this
    // handler fires twice per real acquire. A duplicate call sees the lock already
    // in held -- bail before bumping the VC / recording a bogus self-acquire (l==lp)
    // that would otherwise cross-match as a size-2 deadlock. (A genuine recursive
    // reacquire on a non-recursive mutex is UB anyway.)
    if (g_spd.held[t].count(l)) return;

    DeadVC C_pred       = g_spd.C[t];
    std::set<void*> held_old = g_spd.held[t];
    g_spd.C[t][t] += 1;
    g_spd.gcnt[l] += 1;
    g_spd.held[t].insert(l);
    g_spd.all_locks.insert(l);
    uint64_t cur_gen = g_spd.gen++;

    SPD_CSEntry ce;
    ce.gen = cur_gen;
    ce.C_acq = g_spd.C[t];
    ce.has_rel = false;
    g_spd.cshist[std::make_pair(t, l)].push_back(std::move(ce));

    for (void* lp : held_old) {
        SPD_AcqEntry ae;
        ae.C_pred = C_pred;
        ae.C_acq = g_spd.C[t];
        ae.gen = cur_gen;
        g_spd.acqhist[std::make_tuple(t, l, lp)].push_back(std::move(ae));
    }

    for (int u = 0; u < g_spd_next_tid.load(); ++u) {
        if (u == t) continue;
        for (void* lp : held_old) {
            SPD_Pattern4 pat{u, lp, t, l};
            DeadVC I_in = g_spd.get_I(pat);
            I_in.join(C_pred);
            SPD_CheckRes r = spd_check_locked(u, lp, t, l, std::move(I_in));
            g_spd.I[pat] = std::move(r.I);
            if (r.deadlock) {
                uint64_t a = cur_gen, b = r.paired_gen;
                int ta = t;  void* la = l;
                int tb = u;  void* lb = lp;
                if (a > b) { uint64_t tg=a; a=b; b=tg; int tt=ta; ta=tb; tb=tt; void* tl=la; la=lb; lb=tl; }
                if (g_spd.reported.insert(std::make_pair(a, b)).second) {
                    spd_print_deadlock(ta, la, tb, lb, loc);
                }
            }
        }
    }
}

void __RVC_SPD_unlock(pthread_t tid, void* l, char* /*loc*/) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[t].resize(n);
    g_spd.C[t][t] += 1;
    auto it = g_spd.cshist.find(std::make_pair(t, l));
    if (it != g_spd.cshist.end() && !it->second.empty()) {
        auto& back = it->second.back();
        back.has_rel = true;
        back.C_rel   = g_spd.C[t];
    }
    g_spd.held[t].erase(l);
}

void __RVC_SPD_read(pthread_t tid, void* x, char* /*loc*/) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[t].resize(n);
    auto it = g_spd.LW.find(x);
    if (it != g_spd.LW.end()) g_spd.C[t].join(it->second);
    g_spd.C[t][t] += 1;
}

void __RVC_SPD_write(pthread_t tid, void* x, char* /*loc*/) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[t].resize(n);
    g_spd.C[t][t] += 1;
    g_spd.LW[x] = g_spd.C[t];
}

void __RVC_SPD_create(pthread_t parent, void* child_addr) {
    if (!__crv_enable_deadlock) return;
    int pidx = spd_ensure_registered(parent);
    unsigned long child_key = (unsigned long)child_addr;
    int cidx;
    {
        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);
        if (g_spd.tid_map.count(child_key)) return;
        cidx = g_spd_next_tid.fetch_add(1);
        g_spd.tid_map[child_key] = cidx;
    }
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[pidx].resize(n);
    g_spd.C[cidx] = g_spd.C[pidx];
    g_spd.C[cidx].resize(n);
    g_spd.C[pidx][pidx] += 1;
    g_spd.held[cidx];
}

void __RVC_SPD_join(pthread_t tid, void* child_addr) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    unsigned long ckey = (unsigned long)child_addr;
    int cidx;
    {
        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);
        auto it = g_spd.tid_map.find(ckey);
        if (it == g_spd.tid_map.end()) return;
        cidx = it->second;
        g_spd.tid_map.erase(it);   // 防 pthread_t 复用(参考 UAF RaceHB join)
    }
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    int n = g_spd_next_tid.load();
    g_spd.C[t].resize(n);
    g_spd.C[t][t] += 1;
    g_spd.C[t].join(g_spd.C[cidx]);
    g_spd.C.erase(cidx);     // 清理已结束 child 的状态(pthread_t 可能被复用)
    g_spd.held.erase(cidx);
}

static ThreadStateRac* getTSRac(pthread_t tid) {
    unsigned long key = (unsigned long)tid;
    while (true) {
        {
            std::lock_guard<std::mutex> lk(g_ts_map_mtx);
            auto it = g_ts_map.find(key);
            if (it != g_ts_map.end()) {
                ThreadStateRac* ts = it->second;
                {
                    std::lock_guard<std::mutex> lk2(g_tid_mtx);
                    if (ts->vc.size() < g_num_threads)
                        ts->vc.resize(g_num_threads);
                }
                return ts;
            }
        }
        std::this_thread::yield();
    }
}

/* Look up ThreadStateRac by pthread_t (for join) */
static ThreadStateRac* findTS(unsigned long ptid) {
    std::lock_guard<std::mutex> lk(g_ts_map_mtx);
    auto it = g_ts_map.find(ptid);
    if (it != g_ts_map.end()) return it->second;
    return nullptr;
}

static void reportRace(void* addr, AccessType access, int current_tid, const Epoch& prev_epoch, const char* loc) {
/* dedup: don't report same (addr, tid) combination */
    {
        std::lock_guard<std::mutex> lk(g_report_mtx);
        auto key = std::make_tuple(addr, current_tid, std::string(loc ? loc : ""));
        if (g_reported.count(key)) return;
        g_reported.insert(key);
    }
    std::cout << "======================================" << std::endl;
    std::cout << "[RVC] DATA RACE DETECTED" << std::endl;
    std::cout << "  Address: " << addr << std::endl;
    std::cout << "  Current thread " << current_tid << " performs " << (access == ACCESS_READ ? "READ" : "WRITE") << std::endl;
    if (!prev_epoch.isEmpty()) {
        std::cout << "  Conflicting with thread " << prev_epoch.tid << " at epoch (" << prev_epoch.time << ", " << prev_epoch.tid << ")" << std::endl;
    }
    if (loc)
        std::cout << "  Location: " << loc << std::endl;
    std::cout << "======================================" << std::endl;
}

//Current epoch of a thread: (C_t[t], t)
static Epoch currentEpoch(ThreadStateRac* ts) {
    return Epoch(ts->vc[ts->tid], ts->tid);
}

static void checkRead(ThreadStateRac* ts, void* addr, const char* loc){
    std::lock_guard<std::mutex> lk(g_var_mtx);
    VarMeta& meta = g_var_meta[addr];
    Epoch cur = currentEpoch(ts);
    /* Step 1: check write-read race */
    if (!meta.W.isEmpty() && !ts->vc.epochHB(meta.W)) {
        /* W_x is not HB-before current thread → race! */
        reportRace(addr, ACCESS_READ, ts->tid, meta.W, loc);
    }
    /* Step 2: update read state */
    if (!meta.read_is_vc && meta.R_epoch.isEmpty()) {
        /* No previous read: store as epoch */
        meta.R_epoch = cur;
    } else if (!meta.read_is_vc) {
        /* R is an Epoch */
        if (meta.R_epoch.tid == ts->tid) {
            /* Same thread: just update time */
            meta.R_epoch = cur;
        } else if (ts->vc.epochHB(meta.R_epoch)) {
            /* Current epoch is HB-after R_epoch: overwrite with new epoch */
            meta.R_epoch = cur;
        } else {
            /* Different thread, not HB-ordered: switch to VC */
            meta.R_vc = VectorClock(g_num_threads);
            meta.R_vc[meta.R_epoch.tid] = meta.R_epoch.time;
            meta.R_vc[ts->tid] = cur.time;
            meta.read_is_vc = true;
        }
    } else {
        /* R is a VC: update current thread's entry */
        meta.R_vc.resize(g_num_threads);
        if (meta.R_vc[ts->tid] < cur.time)
            meta.R_vc[ts->tid] = cur.time;
    }
}

static void checkWrite(ThreadStateRac* ts, void* addr, const char* loc){
    std::lock_guard<std::mutex> lk(g_var_mtx);
    VarMeta& meta = g_var_meta[addr];
    Epoch cur = currentEpoch(ts);
    /* Step 1: check write-write race */
    if (!meta.W.isEmpty() && !ts->vc.epochHB(meta.W)) {
        /* W_x is not HB-before current thread → race! */
        reportRace(addr, ACCESS_WRITE, ts->tid, meta.W, loc);
    }
    /* Step 2: check read-write race */
    if (!meta.read_is_vc && !meta.R_epoch.isEmpty()) {
        /* R is an Epoch */
        if (!ts->vc.epochHB(meta.R_epoch)) {
            /* R_x is not HB-before current thread → race! */
            reportRace(addr, ACCESS_WRITE, ts->tid, meta.R_epoch, loc);
        }
    } else if (meta.read_is_vc) {
        /* R is a VC: check if current thread is not HB-after all readers */
        meta.R_vc.resize(g_num_threads);
        for (int i = 0; i < meta.R_vc.size(); i++) {
            if (meta.R_vc[i] > 0 && i != ts->tid) {
                Epoch read_epoch(meta.R_vc[i], i);
                if (!ts->vc.epochHB(read_epoch)) {
                    reportRace(addr, ACCESS_WRITE, ts->tid, read_epoch, loc);
                    break;
                }
            }
        }
    }
    /* Step 3: update write state, reset read state */
    meta.W = cur;
    meta.R_epoch = Epoch();
    meta.R_vc = VectorClock();
    meta.read_is_vc = false;
}

void __RVC_RaceHB_read(pthread_t tid, void* addr, const char* loc) {
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    checkRead(ts, addr, loc);
}

void __RVC_RaceHB_write(pthread_t tid, void* addr, const char* loc) {
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    checkWrite(ts, addr, loc);
}

void __RVC_RaceHB_lock(pthread_t tid, void* lock) {
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        LockMeta& lmeta = g_lock_meta[lock];
        lmeta.vc.resize(g_num_threads);
        ts->vc.join(lmeta.vc);
    }
}

void __RVC_RaceHB_unlock(pthread_t tid, void* lock){
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        LockMeta& lmeta = g_lock_meta[lock];
        /* C_lock = C_t (copy current VC to lock) */
        lmeta.vc = ts->vc;
        /* C_t[t]++ (increment own clock) */
        ts->vc.resize(g_num_threads);
        ts->vc[ts->tid]++;
    }
}

void __RVC_RaceHB_parentinit(pthread_t parent_tid) {
    printf("parents threads vectorclock create, tid=%ld;\n", parent_tid);
    unsigned long key = (unsigned long)parent_tid;
    ThreadStateRac* parent_ts = new ThreadStateRac();
    parent_ts->ptid = parent_tid;
    {
        std::lock_guard<std::mutex> lk(g_tid_mtx);
        parent_ts->tid = g_next_tid++;
        g_num_threads = g_next_tid;
    }
    parent_ts->vc.resize(g_num_threads);
    parent_ts->vc[parent_ts->tid] = 1;
    {
        std::lock_guard<std::mutex> lk(g_ts_map_mtx);
        g_ts_map[key] = parent_ts;
    }
}

void __RVC_RaceHB_create(pthread_t parent_tid, void* child_thread) {
    if (!__crv_enable_datarace) return;
    ThreadStateRac* parent_ts = getTSRac(parent_tid);
    pthread_t child_tid = (pthread_t)(unsigned long)child_thread;
    int child_index;
    {
        std::lock_guard<std::mutex> lk(g_tid_mtx);
        child_index = g_next_tid++;
        g_num_threads = g_next_tid;
    }
    ThreadStateRac* child_ts = new ThreadStateRac();
    child_ts->ptid = child_tid;
    child_ts->tid = child_index;
    parent_ts->vc.resize(g_num_threads);
    child_ts->vc = parent_ts->vc;
    parent_ts->vc[parent_ts->tid]++;
    child_ts->vc[child_ts->tid] = 1;
    {
        std::lock_guard<std::mutex> lk(g_ts_map_mtx);
        unsigned long key = (unsigned long)child_tid;
        g_ts_map[key] = child_ts;
    }
}

void __RVC_RaceHB_join(pthread_t tid, void* joined_thread){
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    unsigned long joined_key = (unsigned long)joined_thread;
    ThreadStateRac* joined_ts = findTS(joined_key);
    if (joined_ts) {
        ts->vc.join(joined_ts->vc);
        {
            std::lock_guard<std::mutex> lk(g_ts_map_mtx);
            g_ts_map.erase(joined_key);
        }
        delete joined_ts;
    }
}

void __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc) {
    if (!__rvc_pattern_initialized) __rvc_pattern_init();
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    pthread_t tid = pthread_self();
    int t = __rvc_pattern_get_thread_index(tid);
    if (t < 0) return;

    RVC_VectorClock* tvc = &mon->thread_vcs[t];
    int category = (event_type < (int)(sizeof(__rvc_event_vc_category)/sizeof(int)))
                  ? __rvc_event_vc_category[event_type] : 0;

    RVC_VectorClock event_vc;
    rvc_vc_copy(&event_vc, tvc);

    if (mutex_addr != NULL) {
        RVC_VectorClock* mutex_vc = rvc_get_lock_vc(mutex_addr);
        if (mutex_vc) rvc_vc_merge(&event_vc, mutex_vc);
    }
    if (addr != NULL) {
        RVC_VectorClock* cond_vc = rvc_get_lock_vc(addr);
        if (cond_vc) rvc_vc_merge(&event_vc, cond_vc);
    }
    rvc_vc_increment(&event_vc, t);

    if (addr != NULL) {
        RVC_VectorClock* cond_vc = rvc_get_lock_vc(addr);
        if (cond_vc) rvc_vc_copy(cond_vc, &event_vc);
    }
    rvc_vc_copy(tvc, &event_vc);

    int old_count = mon->candidate_count;
    for (int ci = old_count - 1; ci >= 0; ci--) {
        RVC_Candidate* c = &mon->candidates[ci];
        if (c->matched_pos >= RVC_PATTERN_LEN) continue;
        int next_pos = c->matched_pos;
        int next_event = mon->pattern_events[next_pos];
        if (next_event != event_type) continue;
        if (next_pos > 0 && c->matched_addrs[0] != addr) continue;
        if (next_pos > 0) {
            RVC_VectorClock* prev_vc = &c->matched_vcs[next_pos - 1];
            if (rvc_vc_happens_before(&event_vc, prev_vc))
                continue;
        }
        int should_create_new = (next_pos > 0);
        if (should_create_new && mon->candidate_count >= RVC_MAX_CANDIDATES)
            continue;
        RVC_Candidate* target;
        if (should_create_new) {
            target = &mon->candidates[mon->candidate_count];
            *target = *c;
            mon->candidate_count++;
        } else {
            target = c;
        }
        rvc_vc_copy(&target->matched_vcs[next_pos], &event_vc);
        target->matched_addrs[next_pos] = addr;
        target->matched_types[next_pos] = event_type;
        target->matched_locs[next_pos] = loc;
        target->matched_pos++;
        if (target->matched_pos >= RVC_PATTERN_LEN) {
            mon->violation_detected = 1;
            __rvc_pattern_report();
        }
    }
    if (mon->pattern_events[0] == event_type) {
        if (mon->candidate_count < RVC_MAX_CANDIDATES) {
            RVC_Candidate* c = &mon->candidates[mon->candidate_count++];
            c->matched_pos = 0;
            rvc_vc_copy(&c->matched_vcs[0], &event_vc);
            c->matched_addrs[0] = addr;
            c->matched_types[0] = event_type;
            c->matched_locs[0] = loc;
            c->matched_pos = 1;
            if (c->matched_pos >= RVC_PATTERN_LEN) {
                mon->violation_detected = 1;
                __rvc_pattern_report();
            }
        }
    }

    if (mon->event_log_count < RVC_MAX_EVENTS) {
        RVC_EventLogEntry* entry = &mon->event_log[mon->event_log_count];
        entry->event_type = event_type;
        entry->addr = addr;
        rvc_vc_copy(&entry->vc, &event_vc);
        entry->loc = loc;
        mon->event_log_count++;
    }

    __rvc_backward_check(mon, event_type, addr, loc, &event_vc);
}

void __rvc_pattern_report(void) {
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    for (int ci = 0; ci < mon->candidate_count; ci++) {
        RVC_Candidate* c = &mon->candidates[ci];
        if (c->matched_pos >= RVC_PATTERN_LEN) {
            printf("Pattern matched events:\n");
            printf("  malloc at loc=%s\n", c->matched_locs[0]);
            printf("  free at loc=%s\n", c->matched_locs[1]);
            printf("  dref at loc=%s\n", c->matched_locs[2]);
            char* loc = c->matched_locs[RVC_PATTERN_LEN - 1];
            (void)loc;
            {
            		printf("[UAF] Use-After-Free detected! malloc -> free -> dref at loc=%s\n", loc);
            		__RVC_uaf_reset();
            	}
        }
    }
}

void
__RVC_uaf_lock(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_lock(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_LOCK, addr, loc);
}

void
__RVC_uaf_unlock(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_unlock(tid, addr, loc);
    __RVC_RaceHB_unlock(tid, addr);
    __rvc_pattern_event(RVC_EVENT_UNLOCK, addr, loc);
}

void
__RVC_uaf_read(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_read(tid, addr, loc);
    __RVC_RaceHB_read(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_READ, addr, loc);
}

void
__RVC_uaf_write(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_write(tid, addr, loc);
    __RVC_RaceHB_write(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_WRITE, addr, loc);
}

void
__RVC_uaf_signal(pthread_t tid, void* addr, char* loc)
{
    __rvc_pattern_event(RVC_EVENT_SIGNAL, addr, loc);
}

void
__RVC_uaf_wait(pthread_t tid, void* addr, void* mutex_addr, char* loc)
{
    __rvc_pattern_wait_event(RVC_EVENT_WAIT, addr, mutex_addr, loc);
}

void
__RVC_uaf_thread_create(pthread_t tid, void* addr, char* loc)
{
    // Establish HB edge: parent -> child (POPL24)
    if (!__rvc_pattern_initialized) __rvc_pattern_init();
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    pthread_t parent_tid = pthread_self();
    int parent_idx = __rvc_pattern_get_thread_index(parent_tid);
    if (parent_idx >= 0 && mon->created_count < RVC_MAX_THREADS) {
        rvc_vc_increment(&mon->thread_vcs[parent_idx], parent_idx);
        pthread_t child_tid = (pthread_t)(unsigned long)addr;
        mon->created_thread_ids[mon->created_count] = child_tid;
        rvc_vc_copy(&mon->created_thread_vcs[mon->created_count], &mon->thread_vcs[parent_idx]);
        mon->created_count++;
    }
    __RVC_SPD_create(tid, addr);
    __RVC_RaceHB_create(tid, addr);
    (void)tid;
}

void
__RVC_uaf_thread_join(pthread_t tid, void* addr, char* loc)
{
    // Establish HB edge: child -> parent (POPL24)
    if (!__rvc_pattern_initialized) __rvc_pattern_init();
    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;
    pthread_t parent_tid = pthread_self();
    int parent_idx = __rvc_pattern_get_thread_index(parent_tid);
    pthread_t child_tid = (pthread_t)(unsigned long)addr;
    int child_idx = __rvc_pattern_get_thread_index(child_tid);
    if (parent_idx >= 0 && child_idx >= 0) {
        rvc_vc_merge(&mon->thread_vcs[parent_idx], &mon->thread_vcs[child_idx]);
        rvc_vc_increment(&mon->thread_vcs[parent_idx], parent_idx);
    }
    __RVC_SPD_join(tid, addr);
    __RVC_RaceHB_join(tid, addr);
    (void)tid;
}

void
__RVC_uaf_malloc(pthread_t tid, void* addr, char* loc)
{
    {}
    __rvc_pattern_event(RVC_EVENT_MALLOC, addr, loc);
}

void
__RVC_uaf_free(pthread_t tid, void* addr, char* loc)
{
    {}
    __rvc_pattern_event(RVC_EVENT_FREE, addr, loc);
}

void
__RVC_uaf_dref(pthread_t tid, void* addr, char* loc)
{
    {}
    __rvc_pattern_event(RVC_EVENT_DREF, addr, loc);
}

void
__RVC_uaf_A(pthread_t tid, void* addr, char* loc)
{
    {}
    __rvc_pattern_event(RVC_EVENT_A, addr, loc);
}

void __RVC_uaf_acquire(pthread_t tid, void* addr, char* loc) {
    __RVC_RaceHB_lock(tid, addr);
}



