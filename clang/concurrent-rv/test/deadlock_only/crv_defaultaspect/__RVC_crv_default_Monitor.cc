#include <assert.h>
#include"__RVC_crv_default_Monitor.h"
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
    RVC_EVENT_ATOMIC_RMW = 8,
    RVC_EVENT_ATOMIC_LOCK = 9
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
    0,  /* atomic_rmw */
    0,  /* atomic_lock */
};

#define RVC_MAX_THREADS 64
#define RVC_PATTERN_LEN 2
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
    const char* loc = nullptr;
};

// size-2 pattern: ⟨u, l', t, l⟩ — t 持 l' 获 l; 配对 u 持 l 获 l'
using SPD_Pattern4 = std::tuple<int, void*, int, void*>;
// ---- size-N abstract-pattern deadlock (PLDI'23 SDP §4.4) ----
static const int g_spd_max_cycle = 16;   // 环长度上限（全局可调）
// abstract acquire 的 key: ⟨t, l, L⟩ — 线程 t 持锁集 L 获锁 l
using SPD_AbsKey = std::tuple<int, void*, std::set<void*>>;
// pattern 验证状态（Algorithm 2 在线化）
struct SPD_PatState {
    std::vector<SPD_AbsKey> ring;   // 环上各 abstract acquire 的 key（首尾衔接）
    std::vector<void*>     locks;   // 规范化锁序列（pattern id）
    std::vector<size_t>    ptr;     // 各 F 的推进指针（单调，Corollary 4.5）
    DeadVC I;                       // 跨迭代复用的闭包（Proposition 4.4）
    bool exhausted = false;
    bool reported = false;
};
// ----全局锁 + 原子(放 struct 前, 让成员函数 get_I 能引用 g_spd_next_tid)----
std::atomic<int> g_spd_next_tid{0};   // 下一个 idx = 当前线程总数(VC 维度)
// DeadlockState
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
    std::map<std::pair<int,void*>, size_t> cs_ptr; // (t,l) -> CSHist 增量闭包扫描进度
    // size-N: abstract acquire 表、锁依赖索引、pattern 验证状态
    std::map<SPD_AbsKey, std::deque<SPD_AcqEntry>> absacq;      // (t,l,L) -> F 序列
    std::map<void*, std::set<void*>> lockdep;                    // x -> {y}: 有人持 x 获过 y
    std::map<void*, std::set<SPD_AbsKey>> lockdep_keys;          // x -> {L 含 x 的 abskey}
    std::map<std::vector<void*>, SPD_PatState> patstate;         // 规范化锁序列 -> 状态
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
        const_cast<VectorClock*>(this)->resize(n);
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
    VectorClock vc;   /* Hl: HB time of last rel(l) */
    VectorClock pvc;  /* Pl: WCP time of last rel(l) — Pt of the releaser, local clock NOT included (PLDI'17 Alg.1 line 9) */
};

/* WCP: one held critical-section frame (acquire..release) */
struct HeldCS {
    void* lock;
    std::set<void*> R;   /* vars read inside this CS */
    std::set<void*> W;   /* vars written inside this CS */
};

/* ------ Per-thread state ------ */
struct  ThreadStateRac{
    int tid;
    VectorClock vc;    /* Ht: HB clock (joined at acquire, published at release) */
    VectorClock pvc;   /* Pt: WCP-predecessor clock (Alg.1 lines 2,4-6,11,12) */
    std::vector<HeldCS> held; /* held critical sections, innermost last */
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

static int __rvc_pattern_events[RVC_PATTERN_LEN] = {0, 1};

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
static std::map<std::pair<void*,int>, std::deque<VectorClock>> g_wcp_acq_q;
static std::map<std::pair<void*,int>, std::deque<VectorClock>> g_wcp_rel_q;
static std::map<std::pair<void*,void*>, VectorClock> g_wcp_Lr;
static std::map<std::pair<void*,void*>, VectorClock> g_wcp_Lw;
static std::mutex g_report_mtx;
static std::set<std::tuple<void*, int, std::string>> g_reported;
extern "C" int __crv_enable_deadlock = 0;
extern "C" int __crv_enable_datarace = 0;
extern "C" void __RVC_set_deadlock(pthread_t tid) { (void)tid; __crv_enable_deadlock = 1; }
extern "C" void __RVC_set_datarace(pthread_t tid) { (void)tid; __crv_enable_datarace = 1; }


int __RVC_crv_default_violation = 0;

void
__RVC_crv_default_reset(void)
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
        printf("  lock at loc=%s\n", mon->event_log[chosen[0]].loc);
        printf("  unlock at loc=%s\n", mon->event_log[chosen[1]].loc);
        char* loc = mon->event_log[chosen[RVC_PATTERN_LEN - 1]].loc;
        (void)loc;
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
                std::pair<int,void*> key = std::make_pair(t, lock);
                auto it = g_spd.cshist.find(key);
                if (it == g_spd.cshist.end()) continue;
                auto& q = it->second;
                /* Stateless binary search (was: shared incremental cs_ptr).
                 * C_acq snapshots within one (t,l) deque are monotone
                 * non-decreasing (thread clocks only grow), so the entries
                 * covered by T (C_acq <= T) form a prefix; binary-search its
                 * length, O(log n), no cross-call state. The old shared
                 * pointer was advanced by ALL closure callers (every
                 * size-2 pattern's I and every size-N patstate's I) whose
                 * T are NOT mutually monotone: a large-T caller pushed the
                 * pointer past entries a later small-T caller had not
                 * covered, corrupting its closure in both directions
                 * (joining uncovered C_rel -> closure too large / skipped
                 * covered entries -> closure too small). */
                size_t lo = 0, hi = q.size();
                while (lo < hi) {
                    size_t mid = lo + (hi - lo) / 2;
                    if (q[mid].C_acq.leq(T)) lo = mid + 1;
                    else hi = mid;
                }
                if (lo > 0) found.emplace_back(t, &q[lo-1]);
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
    printf("[RVC-Deadlock] SYNC-PRESERVING DEADLOCK PREDICTED (size-2)\n");
    printf("  Thread %d waits for lock %p\n", ta, la);
    printf("  Thread %d waits for lock %p\n", tb, lb);
    if (loc) printf("  observed at %s\n", loc);
    printf("======================================\n");
    fflush(stdout);
}

// DFS 从 cur 沿 lockdep 找回 target 的路径; path=[start..cur], 闭合边 cur->target.
static void spd_dfs_cycles(void* cur, void* target, std::vector<void*>& path,
                           std::set<void*>& visited,
                           std::vector<std::vector<void*>>& out) {
    if ((int)path.size() >= g_spd_max_cycle) return;
    auto it = g_spd.lockdep.find(cur);
    if (it == g_spd.lockdep.end()) return;
    for (void* nxt : it->second) {
        if (nxt == target) {
            if (path.size() >= 2) out.push_back(path);   // 环长 = path.size()+1 >= 3
            continue;
        }
        if (visited.count(nxt)) continue;
        visited.insert(nxt);
        path.push_back(nxt);
        spd_dfs_cycles(nxt, target, path, visited, out);
        path.pop_back();
        visited.erase(nxt);
    }
}

// 注册 pattern: 环锁序列 path+[lp]; 每条边取最新 abskey; 约束(线程/锁互异, Li 两两不交).
static void spd_register_pattern(const std::vector<void*>& path, void* lp) {
    std::vector<void*> ring_locks = path;
    ring_locks.push_back(lp);
    size_t k = ring_locks.size();
    if ((int)k < 3 || (int)k > g_spd_max_cycle) return;
    std::vector<SPD_AbsKey> ring;
    std::set<int> ring_threads;
    std::vector<std::set<void*>> ring_Ls;
    for (size_t i = 0; i < k; ++i) {
        void* x = ring_locks[i];
        void* y = ring_locks[(i+1) % k];
        SPD_AbsKey best;
        uint64_t best_gen = 0; bool found = false;
        auto kit = g_spd.lockdep_keys.find(x);
        if (kit == g_spd.lockdep_keys.end()) return;
        for (const auto& akey : kit->second) {
            if (std::get<1>(akey) != y) continue;
            auto fit = g_spd.absacq.find(akey);
            if (fit == g_spd.absacq.end() || fit->second.empty()) continue;
            uint64_t g = fit->second.back().gen;
            if (!found || g > best_gen) { found = true; best = akey; best_gen = g; }
        }
        if (!found) return;
        ring.push_back(best);
        ring_threads.insert(std::get<0>(best));
        ring_Ls.push_back(std::get<2>(best));
    }
    if (ring_threads.size() != k) return;   // 线程互不相同
    for (size_t i = 0; i < k; ++i)           // Li 两两不交 (论文 Dabs 定义)
        for (size_t j = i+1; j < k; ++j)
            for (void* lx : ring_Ls[i])
                if (ring_Ls[j].count(lx)) return;
    size_t minpos = 0;                        // 规范化: 旋转到最小地址锁
    for (size_t i = 1; i < k; ++i) if (ring_locks[i] < ring_locks[minpos]) minpos = i;
    std::vector<void*> pid;
    SPD_PatState ps;
    for (size_t i = 0; i < k; ++i) {
        pid.push_back(ring_locks[(minpos+i)%k]);
        ps.ring.push_back(ring[(minpos+i)%k]);
    }
    if (g_spd.patstate.count(pid)) return;
    ps.locks = pid;
    ps.ptr.assign(k, 0);
    ps.I = DeadVC(g_spd_next_tid.load());
    g_spd.patstate[pid] = std::move(ps);
}

static void spd_print_deadlock_N(const SPD_PatState& ps,
                               const std::vector<const SPD_AcqEntry*>& ents) {
    size_t k = ps.ring.size();
    printf("======================================\n");
    printf("[RVC-Deadlock] SYNC-PRESERVING DEADLOCK PREDICTED (size-N, k=%zu)\n", k);
    for (size_t i = 0; i < k; ++i) {
        printf("  Thread %d waits for lock %p, holding {", std::get<0>(ps.ring[i]), std::get<1>(ps.ring[i]));
        for (void* lx : std::get<2>(ps.ring[i])) printf(" %p", lx);
        printf(" }");
        if (ents[i] && ents[i]->loc) printf(" (at %s)", ents[i]->loc);
        printf("\n");
    }
    printf("======================================\n");
    fflush(stdout);
}

// Algorithm 2 在线化: 对每个活跃 pattern 迭代推进指针, 直到报死锁或某 F 耗尽.
static void spd_verify_all_patterns() {
    for (auto& kv : g_spd.patstate) {
        SPD_PatState& ps = kv.second;
        if (ps.exhausted || ps.reported) continue;
        size_t k = ps.ring.size();
        while (true) {
            std::vector<const SPD_AcqEntry*> ents(k, nullptr);
            DeadVC I = ps.I;
            bool lack = false;
            for (size_t i = 0; i < k; ++i) {
                auto fit = g_spd.absacq.find(ps.ring[i]);
                if (fit == g_spd.absacq.end() || ps.ptr[i] >= fit->second.size()) { lack = true; break; }
                ents[i] = &fit->second[ps.ptr[i]];
                I.join(fit->second[ps.ptr[i]].C_pred);
            }
            if (lack) { ps.exhausted = true; break; }
            I = spd_comp_closure_locked(std::move(I));
            ps.I = I;   // Proposition 4.4: 单调复用
            bool all_nleq = true;
            std::vector<size_t> covered;
            for (size_t i = 0; i < k; ++i)
                if (ents[i]->C_acq.leq(I)) { all_nleq = false; covered.push_back(i); }
            if (all_nleq) {
                spd_print_deadlock_N(ps, ents);
                ps.reported = true;
                break;
            }
            bool advanced = false;   // Corollary 4.5: 推进被闭包覆盖的指针
            for (size_t i : covered) {
                auto fit = g_spd.absacq.find(ps.ring[i]);
                if (ps.ptr[i] < fit->second.size()) { ps.ptr[i]++; advanced = true; }
            }
            if (!advanced) { ps.exhausted = true; break; }
        }
    }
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
        ae.loc = loc;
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

    // ---- size-N: 记 abstract acquire + 锁依赖索引 ----
    {
        SPD_AbsKey akey{t, l, held_old};
        SPD_AcqEntry ae2;
        ae2.C_pred = C_pred;
        ae2.C_acq = g_spd.C[t];
        ae2.gen = cur_gen;
        ae2.loc = loc;
        g_spd.absacq[akey].push_back(std::move(ae2));
        for (void* lp : held_old) {
            g_spd.lockdep[lp].insert(l);
            g_spd.lockdep_keys[lp].insert(akey);
        }
    }
    // ---- size-N: 以当前 acquire 闭合的环注册 pattern ----
    for (void* lp : held_old) {
        std::vector<void*> path; path.push_back(l);
        std::set<void*> visited; visited.insert(l);
        std::vector<std::vector<void*>> cycles;
        spd_dfs_cycles(l, lp, path, visited, cycles);
        for (auto& cyc : cycles) spd_register_pattern(cyc, lp);
    }
    // ---- size-N: 主动验证 (设计 b: lock 事件后跑一轮) ----
    spd_verify_all_patterns();
}

void __RVC_SPD_unlock(pthread_t tid, void* l, char* /*loc*/) {
    if (!__crv_enable_deadlock) return;
    int t = spd_ensure_registered(tid);
    std::lock_guard<std::mutex> lk(g_spd_mtx);
    auto it = g_spd.cshist.find(std::make_pair(t, l));
    if (it != g_spd.cshist.end() && !it->second.empty()) {
        auto& back = it->second.back();
        /* Idempotency guard (mirror of the lock-side held guard):
         * unlock is double-instrumented (conc-ptm pre-callback + the
         * aspect 'unlock after' pointcut). The duplicate fire would bump
         * C[t][t] a second time and overwrite back.C_rel with an inflated
         * clock, systematically inflating closures I → over-ordering →
         * suppressed deadlock predictions. A back entry already marked
         * released means this is the duplicate → bail out entirely. */
        if (back.has_rel) return;
        int n = g_spd_next_tid.load();
        g_spd.C[t].resize(n);
        g_spd.C[t][t] += 1;
        back.has_rel = true;
        back.C_rel   = g_spd.C[t];
    }
    g_spd.held[t].erase(l);
    // size-N: unlock 补了 C_rel, 闭包可能变化, 主动验证一轮 (设计 b)
    spd_verify_all_patterns();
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
    std::cout << "[RVC-Datarace] DATA RACE DETECTED" << std::endl;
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

static VectorClock wcp_C(ThreadStateRac* ts) {
    VectorClock c = ts->pvc;
    c.resize(g_num_threads);
    c[ts->tid] = ts->vc[ts->tid];
    return c;
}

static void checkRead(ThreadStateRac* ts, void* addr, const char* loc){
    /* WCP (Alg.1 line 11): Pt := Pt ⊔ ⊔_{l∈held} Lw_{l,x} — done BEFORE
     * computing the event's WCP time Ce, so the join is reflected in Ce. */
    if (!ts->held.empty()) {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        ts->pvc.resize(g_num_threads);
        for (auto& f : ts->held) {
            auto it = g_wcp_Lw.find(std::make_pair(f.lock, addr));
            if (it != g_wcp_Lw.end()) ts->pvc.join(it->second);
        }
    }
    /* Record the read into every enclosing critical section (for rule (a)) */
    for (auto& f : ts->held) f.R.insert(addr);
    /* WCP time of this event: Ce = Pt[tid := Nt]; race checks use Ce, not Ht */
    VectorClock Ce = wcp_C(ts);
    std::lock_guard<std::mutex> lk(g_var_mtx);
    VarMeta& meta = g_var_meta[addr];
    Epoch cur = currentEpoch(ts);
    /* Step 1: check write-read race (WCP-ordered?) */
    if (!meta.W.isEmpty() && !Ce.epochHB(meta.W)) {
        /* W_x is not WCP-before current thread → race! */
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
        } else if (Ce.epochHB(meta.R_epoch)) {
            /* Current epoch is WCP-after R_epoch: overwrite with new epoch */
            meta.R_epoch = cur;
        } else {
            /* Different thread, not WCP-ordered: switch to VC */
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
    /* WCP (Alg.1 line 12): Pt := Pt ⊔ ⊔_{l∈held} (Lr_{l,x} ⊔ Lw_{l,x}) */
    if (!ts->held.empty()) {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        ts->pvc.resize(g_num_threads);
        for (auto& f : ts->held) {
            auto itr = g_wcp_Lr.find(std::make_pair(f.lock, addr));
            if (itr != g_wcp_Lr.end()) ts->pvc.join(itr->second);
            auto itw = g_wcp_Lw.find(std::make_pair(f.lock, addr));
            if (itw != g_wcp_Lw.end()) ts->pvc.join(itw->second);
        }
    }
    /* Record the write into every enclosing critical section (for rule (a)) */
    for (auto& f : ts->held) f.W.insert(addr);
    VectorClock Ce = wcp_C(ts);
    std::lock_guard<std::mutex> lk(g_var_mtx);
    VarMeta& meta = g_var_meta[addr];
    Epoch cur = currentEpoch(ts);
    /* Step 1: check write-write race (WCP-ordered?) */
    if (!meta.W.isEmpty() && !Ce.epochHB(meta.W)) {
        /* W_x is not WCP-before current thread → race! */
        reportRace(addr, ACCESS_WRITE, ts->tid, meta.W, loc);
    }
    /* Step 2: check read-write race */
    if (!meta.read_is_vc && !meta.R_epoch.isEmpty()) {
        /* R is an Epoch */
        if (!Ce.epochHB(meta.R_epoch)) {
            /* R_x is not WCP-before current thread → race! */
            reportRace(addr, ACCESS_WRITE, ts->tid, meta.R_epoch, loc);
        }
    } else if (meta.read_is_vc) {
        /* R is a VC: check if current thread is not WCP-after all readers */
        meta.R_vc.resize(g_num_threads);
        for (int i = 0; i < meta.R_vc.size(); i++) {
            if (meta.R_vc[i] > 0 && i != ts->tid) {
                Epoch read_epoch(meta.R_vc[i], i);
                if (!Ce.epochHB(read_epoch)) {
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
    std::vector<int> other_tids;
    {
        std::lock_guard<std::mutex> lk(g_ts_map_mtx);
        for (auto& kv : g_ts_map)
            if (kv.second->tid != ts->tid) other_tids.push_back(kv.second->tid);
    }
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        LockMeta& lmeta = g_lock_meta[lock];
        /* Ht := Ht ⊔ Hl (HB) */
        lmeta.vc.resize(g_num_threads);
        ts->vc.join(lmeta.vc);
        /* WCP (Alg.1 line 2): Pt := Pt ⊔ Pl */
        lmeta.pvc.resize(g_num_threads);
        ts->pvc.join(lmeta.pvc);
        /* WCP (Alg.1 line 3): Acq_l(t').Enqueue(Ct) for every other thread t' */
        VectorClock Ct = wcp_C(ts);
        for (int tp : other_tids)
            g_wcp_acq_q[std::make_pair(lock, tp)].push_back(Ct);
    }
    /* push held-CS frame (innermost last) */
    ts->held.push_back(HeldCS{lock, {}, {}});
}

void __RVC_RaceHB_unlock(pthread_t tid, void* lock){
    if (!__crv_enable_datarace) return;
    ThreadStateRac* ts = getTSRac(tid);
    /* pop the matching held frame (well-nested locks → innermost match) */
    bool have_frame = false;
    HeldCS frame;
    for (int i = (int)ts->held.size() - 1; i >= 0; --i) {
        if (ts->held[i].lock == lock) {
            frame = std::move(ts->held[i]);
            ts->held.erase(ts->held.begin() + i);
            have_frame = true;
            break;
        }
    }
    /* Idempotency guard: unlock is double-instrumented (conc-ptm pre-
     * callback before the real pthread_mutex_unlock + the aspect 'unlock
     * after' pointcut behind it). The duplicate fire finds no held frame;
     * without this guard it would re-run the rule-(b) drain with an
     * inflated Ct, enqueue a SECOND rel entry per release (permanently
     * skewing the acq/rel FIFO pairing) and double-bump Nt. An unlock
     * whose acquire was never observed also lands here; its CS extents
     * are unknown, so skipping the release bookkeeping is the safer
     * choice anyway. */
    if (!have_frame) return;
    std::vector<int> other_tids;
    {
        std::lock_guard<std::mutex> lk(g_ts_map_mtx);
        for (auto& kv : g_ts_map)
            if (kv.second->tid != ts->tid) other_tids.push_back(kv.second->tid);
    }
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        ts->vc.resize(g_num_threads);
        ts->pvc.resize(g_num_threads);
        VectorClock Ct = wcp_C(ts);
        auto& acq = g_wcp_acq_q[std::make_pair(lock, ts->tid)];
        auto& rel = g_wcp_rel_q[std::make_pair(lock, ts->tid)];
        /* WCP (Alg.1 lines 4-6, rule (b)): while the oldest acquire by another
         * thread is already dominated by our C-time, absorb the HB-time of the
         * release paired with it into Pt. */
        while (!acq.empty() && acq.front().leq(Ct)) {
            acq.pop_front();
            if (!rel.empty()) {
                ts->pvc.join(rel.front());
                rel.pop_front();
            }
        }
        /* WCP (Alg.1 lines 7-8, rule (a)): publish Ht into Lr/Lw for every
         * variable read/written inside this critical section. */
        if (have_frame) {
            for (void* x : frame.R) {
                VectorClock& v = g_wcp_Lr[std::make_pair(lock, x)];
                v.resize(g_num_threads);
                v.join(ts->vc);
            }
            for (void* x : frame.W) {
                VectorClock& v = g_wcp_Lw[std::make_pair(lock, x)];
                v.resize(g_num_threads);
                v.join(ts->vc);
            }
        }
        LockMeta& lmeta = g_lock_meta[lock];
        /* Hl := Ht (HB publish) */
        lmeta.vc = ts->vc;
        /* WCP (Alg.1 line 9): Pl := Pt — note Pt, NOT Ct: the releaser's own
         * local clock is deliberately NOT published; this is what lets WCP
         * see races on plain accesses that HB would order away. */
        lmeta.pvc = ts->pvc;
        /* WCP (Alg.1 line 10): Rel_l(t').Enqueue(Ht) for every other thread t' */
        for (int tp : other_tids)
            g_wcp_rel_q[std::make_pair(lock, tp)].push_back(ts->vc);
        /* Nt bump (paper: before the next event; doing it here is equivalent) */
        ts->vc[ts->tid]++;
    }
}

void __RVC_RaceHB_atomic_rmw(pthread_t tid, void* addr, const char* loc) {
    if (!__crv_enable_datarace) return;   /* guard like every other RaceHB handler */
    (void)loc;
    ThreadStateRac* ts = getTSRac(tid);
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        LockMeta& lmeta = g_lock_meta[addr];
        lmeta.vc.resize(g_num_threads);
        ts->vc.join(lmeta.vc);
        lmeta.vc = ts->vc;
        ts->vc.resize(g_num_threads);
        ts->vc[ts->tid]++;
    }
}

/* __sync spinlock primitives (__sync_lock_test_and_set / __sync_lock_release):
 * modeled as a LOCK on that address — unlike atomic_rmw (pure WCP, H-only),
 * the release side publishes H (own clock INCLUDED) into the P domain so a
 * spinlock handoff orders the previous holder's OWN critical-section
 * accesses in Ce. Without this, every spinlock-guarded access is reported
 * (lock-free-object-pool: 430 FPs). RMW CAS/fetch_* stay pure WCP — that is
 * what keeps lost-update defects (rc_lfo_pos_02 Bug A) detectable. */
void __RVC_RaceHB_atomic_lock(pthread_t tid, void* addr, const char* loc) {
    if (!__crv_enable_datarace) return;
    (void)loc;
    ThreadStateRac* ts = getTSRac(tid);
    {
        std::lock_guard<std::mutex> lk(g_lock_mtx);
        LockMeta& lmeta = g_lock_meta[addr];
        lmeta.vc.resize(g_num_threads);
        lmeta.pvc.resize(g_num_threads);
        ts->vc.resize(g_num_threads);
        ts->pvc.resize(g_num_threads);
        ts->vc.join(lmeta.vc);
        ts->pvc.join(lmeta.pvc);
        lmeta.vc = ts->vc;
        lmeta.pvc = ts->vc;   /* publish H (own clock included) — full barrier view */
        ts->vc[ts->tid]++;
    }
}

/* [FIX malloc-reuse FP] A freed-and-reallocated block starts a FRESH object
 * lifetime: the stale W/R shadow left by the previous incarnation's
 * accesses (ordered only via the ALLOCATOR's internal locks, invisible to
 * the monitor) produced false races at the producer's field writes
 * (C-Thread-Pool thpool_add_work :206/:207: main writes the re-malloc'd
 * job's fields while the shadow still holds a worker's old reads of the
 * freed job at the same address). On a malloc-family return, drop the
 * variable shadow for [base, base+size). Clocks and Pt are untouched —
 * lock/atomic semantics and WCP predictions are unaffected; a
 * use-after-free BEFORE reuse keeps its old shadow (still detectable).
 * NOTE: linear scan over g_var_meta per allocation — fine at current
 * scale (pool-based programs stabilize addresses); revisit if huge. */
void __RVC_RaceHB_mem_alloc(pthread_t tid, void* base, unsigned long size) {
    if (!__crv_enable_datarace) return;
    (void)tid;
    if (base == NULL || size == 0) return;
    {
        std::lock_guard<std::mutex> lk(g_var_mtx);
        for (auto it = g_var_meta.begin(); it != g_var_meta.end(); ) {
            if (it->first >= base && it->first < (void*)((char*)base + size))
                it = g_var_meta.erase(it);
            else
                ++it;
        }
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
    parent_ts->pvc.resize(g_num_threads);
    child_ts->vc = parent_ts->vc;
    child_ts->pvc = parent_ts->pvc;   /* WCP: fork also propagates Pt */
    /* fork/join is thread-structure-forced order (NOT lock-mediated). The
     * WCP paper's formal model has no fork/join events, so propagating bare
     * Pt leaves the parent's OWN pre-create writes unordered in the child's
     * Ce -> false positives on create-edge-protected code (rc_neg_02). Carry
     * the parent's own clock Nt (= vc[tid], pre-bump) into the child's Pt. */
    if (parent_ts->vc[parent_ts->tid] > child_ts->pvc[parent_ts->tid])
        child_ts->pvc[parent_ts->tid] = parent_ts->vc[parent_ts->tid];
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
        ts->pvc.resize(g_num_threads);
        ts->pvc.join(joined_ts->pvc);   /* WCP: join also propagates Pt */
        /* Same as fork: join is thread-structure-forced order, so the child's
         * OWN final clock must enter the joiner's Pt, otherwise accesses
         * after pthread_join stay unordered w.r.t. the child's last writes
         * in Ce -> false positives on join-edge-protected code. */
        if (joined_ts->vc[joined_ts->tid] > ts->pvc[joined_ts->tid])
            ts->pvc[joined_ts->tid] = joined_ts->vc[joined_ts->tid];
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
            char* loc = c->matched_locs[RVC_PATTERN_LEN - 1];
            (void)loc;
        }
    }
}

void
__RVC_crv_default_lock(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_lock(tid, addr, loc);
    {}
    __rvc_pattern_event(RVC_EVENT_LOCK, addr, loc);
}

void
__RVC_crv_default_unlock(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_unlock(tid, addr, loc);
    __RVC_RaceHB_unlock(tid, addr);
    {}
    __rvc_pattern_event(RVC_EVENT_UNLOCK, addr, loc);
}

void
__RVC_crv_default_read(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_read(tid, addr, loc);
    __RVC_RaceHB_read(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_READ, addr, loc);
}

void
__RVC_crv_default_write(pthread_t tid, void* addr, char* loc)
{
    __RVC_SPD_write(tid, addr, loc);
    __RVC_RaceHB_write(tid, addr, loc);
    {}
    __rvc_pattern_event(RVC_EVENT_WRITE, addr, loc);
}

void
__RVC_crv_default_signal(pthread_t tid, void* addr, char* loc)
{
    __rvc_pattern_event(RVC_EVENT_SIGNAL, addr, loc);
}

void
__RVC_crv_default_wait(pthread_t tid, void* addr, void* mutex_addr, char* loc)
{
    __rvc_pattern_wait_event(RVC_EVENT_WAIT, addr, mutex_addr, loc);
}

void
__RVC_crv_default_thread_create(pthread_t tid, void* addr, char* loc)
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
__RVC_crv_default_thread_join(pthread_t tid, void* addr, char* loc)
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
__RVC_crv_default_atomic_rmw(pthread_t tid, void* addr, char* loc)
{
    __RVC_RaceHB_atomic_rmw(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_ATOMIC_RMW, addr, loc);
}

void
__RVC_crv_default_atomic_lock(pthread_t tid, void* addr, char* loc)
{
    __RVC_RaceHB_atomic_lock(tid, addr, loc);
    __rvc_pattern_event(RVC_EVENT_ATOMIC_LOCK, addr, loc);
}

void __RVC_crv_default_acquire(pthread_t tid, void* addr, char* loc) {
    __RVC_RaceHB_lock(tid, addr);
}

void __RVC_crv_default_mem_alloc(pthread_t tid, void* base, unsigned long size) {
    __RVC_RaceHB_mem_alloc(tid, base, size);
}



