package com.runtimeverification.rvmonitor.logicpluginshells.pattern;

import java.io.*;
import java.util.*;

import com.runtimeverification.rvmonitor.c.rvc.CSpecification;
import com.runtimeverification.rvmonitor.core.ast.Event;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShell;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShellResult;
import com.runtimeverification.rvmonitor.logicrepository.parser.logicrepositorysyntax.LogicRepositoryType;
import com.runtimeverification.rvmonitor.util.RVMException;

/**
 * Code generation shell for Pattern logic to C.
 * Generates a C runtime library implementing the PATTERNTRACK algorithm
 * with vector clocks for predictive monitoring of concurrent programs.
 *
 * Fixes applied (vs original paper implementation):
 *   #5: Single global candidate list (no per-thread matching state).
 *   #3: Multiple candidate matches per pattern position.
 *   #4: Address consistency check across matched positions.
 *   Strict independence — only allow concurrent (HB-independent) events to match;
 *         reject both forward and reverse HB for sound data-race detection.
 */
public class CPattern extends LogicPluginShell {
    private CSpecification cSpec;
    private boolean parametric;

    public CPattern() {
        super();
        monitorType = "Pattern";
        outputLanguage = "C";
        this.cSpec = null;
    }

    public CPattern(CSpecification cSpec, boolean parametric) {
        super();
        monitorType = "Pattern";
        outputLanguage = "C";
        this.cSpec = cSpec;
        this.parametric = parametric;
    }

    ArrayList<String> allEvents;

    private ArrayList<String> getEvents(String eventStr) {
        ArrayList<String> events = new ArrayList<String>();
        for (String event : eventStr.trim().split(" ")) {
            if (event.trim().length() != 0)
                events.add(event.trim());
        }
        return events;
    }

    private ArrayList<String> parsePattern(String formula) {
        ArrayList<String> pattern = new ArrayList<String>();
        for (String event : formula.trim().split("\\s+")) {
            if (event.trim().length() > 0)
                pattern.add(event.trim());
        }
        return pattern;
    }

    private Map<String, Integer> buildEventIndexMap(ArrayList<String> events) {
        Map<String, Integer> map = new LinkedHashMap<String, Integer>();
        int idx = 0;
        for (String event : events) {
            map.put(event, idx++);
        }
        return map;
    }

    private Properties getMonitorCode(LogicRepositoryType logicOutput, boolean isSync, boolean isAfl)
            throws RVMException, IOException {
        String rvcPrefix = "__RVC_";
        Properties result = new Properties();

        String formula = logicOutput.getProperty().getFormula();
        String specName = logicOutput.getSpecName() + "_";
        String constSpecName = specName.toUpperCase();

        result.setProperty("rvcPrefix", rvcPrefix);
        result.setProperty("specName", specName);
        result.setProperty("constSpecName", constSpecName);

        ArrayList<String> patternEvents = parsePattern(formula);
        Map<String, Integer> eventIndexMap = buildEventIndexMap(allEvents);

        // Build pattern event index array
        StringBuilder patternArrayInit = new StringBuilder();
        for (int i = 0; i < patternEvents.size(); i++) {
            if (i > 0) patternArrayInit.append(", ");
            String eventName = patternEvents.get(i);
            Integer idx = eventIndexMap.get(eventName);
            if (idx == null) {
                throw new RVMException("Pattern event '" + eventName + "' not found in event list");
            }
            patternArrayInit.append(idx);
        }

        // --- Build event list: always prepend built-in events ---
        String[] builtinEvents = {"lock", "unlock", "read", "write", "signal", "wait", "thread_create", "thread_join", "atomic_rmw", "atomic_lock"};
        LinkedHashSet<String> mergedEvents = new LinkedHashSet<String>();
        for (String b : builtinEvents) mergedEvents.add(b);
        for (String e : allEvents) mergedEvents.add(e);

        ArrayList<String> fullEvents = new ArrayList<String>(mergedEvents);
        Map<String, Integer> fullEventIndexMap = buildEventIndexMap(fullEvents);

        eventIndexMap = fullEventIndexMap;
        allEvents = fullEvents;

        // Rebuild patternArrayInit with full index map
        patternArrayInit = new StringBuilder();
        for (int i = 0; i < patternEvents.size(); i++) {
            if (i > 0) patternArrayInit.append(", ");
            String eventName = patternEvents.get(i);
            Integer idx = fullEventIndexMap.get(eventName);
            if (idx == null) {
                throw new RVMException("Pattern event '" + eventName + "' not found in event list");
            }
            patternArrayInit.append(idx);
        }

        // --- VC category for each event ---
        Map<String, String> vcCategory = new LinkedHashMap<String, String>();
        vcCategory.put("lock", "lock");
        vcCategory.put("unlock", "unlock");
        vcCategory.put("read", "read");
        vcCategory.put("write", "write");
        vcCategory.put("signal", "unlock");   // signal: release-like (publish VC)
        vcCategory.put("wait", "lock");       // wait: acquire-like (merge VC)
        vcCategory.put("thread_create", "generic"); // observation only
        vcCategory.put("thread_join", "generic");   // observation only
        vcCategory.put("atomic_rmw", "generic");    // RaceHB handles via __RVC_RaceHB_atomic_rmw; pattern FSM treats as generic
        vcCategory.put("atomic_lock", "generic");   // __sync spinlock primitives (test_and_set / lock_release): lock-like modeling

        int patternLen = patternEvents.size();

        // ==================== State declaration ====================
        StringBuilder stateDecl = new StringBuilder();
        stateDecl.append("#include <pthread.h>\n");
        stateDecl.append("#include <stdio.h>\n");
        stateDecl.append("#include <stdlib.h>\n");
        stateDecl.append("#include <string.h>\n");
        // C++ standard-library headers required by the SPD-Online deadlock monitor
        // (DeadVC / SPDOnlineState use these types). The framework .h only pulls in
        // <map>/<vector>/<unordered_map>, so the rest must be included here.
        stateDecl.append("#include <atomic>\n");       // std::atomic (g_spd_next_tid)
        stateDecl.append("#include <deque>\n");        // std::deque (cshist / acqhist)
        stateDecl.append("#include <tuple>\n");        // std::tuple, std::make_tuple
        stateDecl.append("#include <set>\n");          // std::set (held, all_locks)
        stateDecl.append("#include <map>\n");          // std::map, std::pair
        stateDecl.append("#include <unordered_map>\n");// std::unordered_map (tid_map, LW, gcnt)
        stateDecl.append("#include <vector>\n");       // std::vector (DeadVC::clock)
        stateDecl.append("#include <mutex>\n");        // std::mutex, std::lock_guard
        stateDecl.append("#include <thread>\n");       // std::this_thread::yield
        stateDecl.append("#include <algorithm>\n");    // std::max
        stateDecl.append("#include <iostream>\n");     // std::cout, std::endl
        stateDecl.append("#include <utility>\n");      // std::move, std::pair, std::make_pair
        stateDecl.append("#include <cstdint>\n");      // uint64_t
        stateDecl.append("#include <string>\n");       // std::string

        // Event type enum
        stateDecl.append("// Event type enumeration (built-in lock/unlock/read/write + user events)\n");
        stateDecl.append("enum {\n");
        for (int i = 0; i < fullEvents.size(); i++) {
            stateDecl.append("    RVC_EVENT_" + fullEvents.get(i).toUpperCase() + " = " + i);
            if (i < fullEvents.size() - 1) stateDecl.append(",");
            stateDecl.append("\n");
        }
        stateDecl.append("};\n\n");

        //ResourceType
        stateDecl.append("//------ Resource: a lock or a condition-variable signal ------\n");
        stateDecl.append(" enum ResourceType { RES_LOCK = 0, RES_SIGNAL = 1 } ;\n");
        stateDecl.append(" enum AccessType { ACCESS_READ = 0, ACCESS_WRITE = 1 };\n\n");

        // VC category lookup table
        stateDecl.append("// VC category: how each event type updates vector clocks\n");
        stateDecl.append("// 0=generic (thread VC only), 1=lock, 2=unlock, 3=read, 4=write\n");
        stateDecl.append("static int __rvc_event_vc_category[] = {\n");
        for (int i = 0; i < fullEvents.size(); i++) {
            String evt = fullEvents.get(i);
            String cat = vcCategory.getOrDefault(evt, "generic");
            String catVal = "0";
            if (cat.equals("lock")) catVal = "1";
            else if (cat.equals("unlock")) catVal = "2";
            else if (cat.equals("read")) catVal = "3";
            else if (cat.equals("write")) catVal = "4";
            stateDecl.append("    " + catVal + ",");
            stateDecl.append("  /* " + evt + " */\n");
        }
        stateDecl.append("};\n\n");

        stateDecl.append("#define RVC_MAX_THREADS 64\n");
        stateDecl.append("#define RVC_PATTERN_LEN " + patternLen + "\n");
        stateDecl.append("#define RVC_MAX_CANDIDATES 64\n");
        stateDecl.append("#define RVC_MAX_ADDR_SLOTS 256\n");
        stateDecl.append("#define RVC_MAX_EVENTS 1024\n\n");

        // Vector Clock structure
        stateDecl.append("// Vector Clock\n");
        stateDecl.append("typedef struct {\n");
        stateDecl.append("    int clocks[RVC_MAX_THREADS];\n");
        stateDecl.append("} RVC_VectorClock;\n\n");

        //***deadlock struct */
        stateDecl.append("// Deadlock struct\n");
        stateDecl.append("struct DeadVC {\n");
        stateDecl.append("    std::vector<unsigned> clock;\n");
        stateDecl.append("    DeadVC() = default;\n");
        stateDecl.append("    explicit DeadVC(int n) : clock(n, 0) {}\n");
        stateDecl.append("    int size() const { return (int)clock.size(); }\n");
        stateDecl.append("    void resize(int n) { if ((int)clock.size() < n) clock.resize(n, 0); }\n");
        stateDecl.append("    unsigned&       operator[](int i)       { return clock[i]; }\n");
        stateDecl.append("    const unsigned& operator[](int i) const { return clock[i]; }\n");
        stateDecl.append("    void join(const DeadVC& other) {\n");
        stateDecl.append("        int n = std::max(size(), other.size());\n");
        stateDecl.append("        const_cast<DeadVC*>(this)->resize(n);\n");
        stateDecl.append("        const_cast<DeadVC&>(other).resize(n);\n");
        stateDecl.append("        for (int i = 0; i < n; i++) if (other[i] > clock[i]) clock[i] = other[i];\n");
        stateDecl.append("    }\n");
        stateDecl.append("    bool leq(const DeadVC& other) const {\n");
        stateDecl.append("        int n = std::max(size(), other.size());\n");
        stateDecl.append("        const_cast<DeadVC*>(this)->resize(n);\n");
        stateDecl.append("        const_cast<DeadVC&>(other).resize(n);\n");
        stateDecl.append("        for (int i = 0; i < n; i++) if (clock[i] > other[i]) return false;\n");
        stateDecl.append("        return true;\n");
        stateDecl.append("    }\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// [acq_id,acq_VC,if_rel,rel_VC] 线程 t 在锁 l 上的某次 acquire\n");
        stateDecl.append("struct SPD_CSEntry {\n");
        stateDecl.append("    uint64_t    gen;\n");
        stateDecl.append("    DeadVC C_acq;\n");
        stateDecl.append("    bool        has_rel;\n");
        stateDecl.append("    DeadVC C_rel;\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// [VC_pre,acq_VC,acq_id] 线程 t 持 l_held 获取 l_acq 的某次 acquire\n");
        stateDecl.append("struct SPD_AcqEntry {\n");
        stateDecl.append("    DeadVC C_pred;\n");
        stateDecl.append("    DeadVC C_acq;\n");
        stateDecl.append("    uint64_t    gen;\n");
        stateDecl.append("    const char* loc = nullptr;\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// size-2 pattern: ⟨u, l', t, l⟩ — t 持 l' 获 l; 配对 u 持 l 获 l'\n");
        stateDecl.append("using SPD_Pattern4 = std::tuple<int, void*, int, void*>;\n");

        stateDecl.append("// ---- size-N abstract-pattern deadlock (PLDI'23 SDP §4.4) ----\n");
        stateDecl.append("static const int g_spd_max_cycle = 16;   // 环长度上限（全局可调）\n");
        stateDecl.append("// abstract acquire 的 key: ⟨t, l, L⟩ — 线程 t 持锁集 L 获锁 l\n");
        stateDecl.append("using SPD_AbsKey = std::tuple<int, void*, std::set<void*>>;\n");
        stateDecl.append("// pattern 验证状态（Algorithm 2 在线化）\n");
        stateDecl.append("struct SPD_PatState {\n");
        stateDecl.append("    std::vector<SPD_AbsKey> ring;   // 环上各 abstract acquire 的 key（首尾衔接）\n");
        stateDecl.append("    std::vector<void*>     locks;   // 规范化锁序列（pattern id）\n");
        stateDecl.append("    std::vector<size_t>    ptr;     // 各 F 的推进指针（单调，Corollary 4.5）\n");
        stateDecl.append("    DeadVC I;                       // 跨迭代复用的闭包（Proposition 4.4）\n");
        stateDecl.append("    bool exhausted = false;\n");
        stateDecl.append("    bool reported = false;\n");
        stateDecl.append("};\n");

        stateDecl.append("// ----全局锁 + 原子(放 struct 前, 让成员函数 get_I 能引用 g_spd_next_tid)----\n");
        stateDecl.append("std::atomic<int> g_spd_next_tid{0};   // 下一个 idx = 当前线程总数(VC 维度)\n");

        stateDecl.append("// DeadlockState\n");
        stateDecl.append("struct SPDOnlineState {\n");
        stateDecl.append("    std::unordered_map<unsigned long, int> tid_map;   // pthread_t -> idx (g_spd_tid_mtx)\n");

        stateDecl.append("    std::map<int, DeadVC>          C;      // idx -> 当前 VC  (g_spd_mtx)\n");
        stateDecl.append("    std::map<int, std::set<void*>>      held;   // idx -> 持锁集   (g_spd_mtx)\n");
        stateDecl.append("    std::unordered_map<void*, DeadVC> LW;  //记录对于变量最后写的VC\n");
        stateDecl.append("    std::unordered_map<void*, uint64_t>    gcnt;\n");
        stateDecl.append("    uint64_t gen = 0;\n");
        stateDecl.append("    std::map<std::pair<int,void*>,        std::deque<SPD_CSEntry>>  cshist; //[[thread, lock_l],[acq_id,acq_VC,if_rel,rel_VC]]\n");
        stateDecl.append("    std::map<std::tuple<int,void*,void*>, std::deque<SPD_AcqEntry>> acqhist;//[[thread,lock_l,l_held],[VC_pre,acq_VC,acq_id]]\n");
        stateDecl.append("    std::set<void*> all_locks;\n");
        stateDecl.append("    std::map<SPD_Pattern4, DeadVC> I;\n");
        stateDecl.append("    std::map<SPD_Pattern4, size_t>      acq_ptr;\n");
        stateDecl.append("    std::map<std::pair<int,void*>, size_t> cs_ptr; // (t,l) -> CSHist 增量闭包扫描进度\n");
        stateDecl.append("    // size-N: abstract acquire 表、锁依赖索引、pattern 验证状态\n");
        stateDecl.append("    std::map<SPD_AbsKey, std::deque<SPD_AcqEntry>> absacq;      // (t,l,L) -> F 序列\n");
        stateDecl.append("    std::map<void*, std::set<void*>> lockdep;                    // x -> {y}: 有人持 x 获过 y\n");
        stateDecl.append("    std::map<void*, std::set<SPD_AbsKey>> lockdep_keys;          // x -> {L 含 x 的 abskey}\n");
        stateDecl.append("    std::map<std::vector<void*>, SPD_PatState> patstate;         // 规范化锁序列 -> 状态\n");
        stateDecl.append("    std::set<std::pair<uint64_t,uint64_t>> reported;\n");
        stateDecl.append("    DeadVC get_I(const SPD_Pattern4& p) const {\n");
        stateDecl.append("        auto it = I.find(p);\n");
        stateDecl.append("        return (it != I.end()) ? it->second : DeadVC(g_spd_next_tid.load());\n");
        stateDecl.append("    }\n");
        stateDecl.append("};\n");

        stateDecl.append("struct SPD_CheckRes { bool deadlock; DeadVC I; uint64_t paired_gen; };\n");

        //***RaceHB struct */
        stateDecl.append("// Epoch\n");
        stateDecl.append("struct Epoch {\n");
        stateDecl.append("    unsigned time;\n");
        stateDecl.append("    int      tid;\n");
        stateDecl.append("    Epoch() : time(0), tid(-1) {}\n");
        stateDecl.append("    Epoch(unsigned t, int id) : time(t), tid(id) {}\n");
        stateDecl.append("    bool isEmpty() const { return tid == -1; }\n");
        stateDecl.append("    bool operator==(const Epoch& o) const {\n");
        stateDecl.append("        return time == o.time && tid == o.tid;\n");
        stateDecl.append("    }\n");
        stateDecl.append("    bool operator!=(const Epoch& o) const { return !(*this == o); }\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// Vector Clock\n");
        stateDecl.append("struct  VectorClock{\n");
        stateDecl.append("    std::vector<unsigned> clock;\n");
        stateDecl.append("    VectorClock() = default;\n");
        stateDecl.append("    explicit VectorClock(int n) : clock(n, 0) {}\n");
        stateDecl.append("    int size() const { return (int)clock.size(); }\n");
        stateDecl.append("    void resize(int n) { if ((int)clock.size() < n) clock.resize(n, 0); }\n");
        stateDecl.append("    unsigned& operator[](int i) { return clock[i]; }\n");
        stateDecl.append("    const unsigned& operator[](int i) const { return clock[i]; }\n");
        stateDecl.append("    void print(){\n");
        stateDecl.append("        printf(\"[\");\n");
        stateDecl.append("        for (int i = 0; i < size(); i++) {\n");
        stateDecl.append("            printf(\"%d \", clock[i]);\n");
        stateDecl.append("        }\n");
        stateDecl.append("        printf(\"]\\n\");\n");
        stateDecl.append("    }\n");

        stateDecl.append("    void join(const VectorClock& other) {\n");
        stateDecl.append("        int n = std::max(size(), other.size());\n");
        stateDecl.append("        const_cast<VectorClock*>(this)->resize(n);\n");
        stateDecl.append("        const_cast<VectorClock&>(other).resize(n);\n");
        stateDecl.append("        for (int i = 0; i < n; i++) {\n");
        stateDecl.append("            if (other[i] > clock[i]) clock[i] = other[i];\n");
        stateDecl.append("        }\n");
        stateDecl.append("    }\n");
        stateDecl.append("    bool leq(const VectorClock& other) const {\n");
        stateDecl.append("        int n = std::max(size(), other.size());\n");
        stateDecl.append("        const_cast<VectorClock*>(this)->resize(n);\n");
        stateDecl.append("        const_cast<VectorClock&>(other).resize(n);\n");
        stateDecl.append("        for (int i = 0; i < n; i++) {\n");
        stateDecl.append("            if (clock[i] > other[i]) return false;\n");
        stateDecl.append("        }\n");
        stateDecl.append("        return true;\n");
        stateDecl.append("    }\n");
        stateDecl.append("    bool epochHB(const Epoch& e) const {\n");
        stateDecl.append("        if (e.isEmpty()) return true;  /* empty epoch is always HB-before */\n");
        stateDecl.append("        if (e.tid >= size()) return false;\n");
        stateDecl.append("        return clock[e.tid] >= e.time;\n");
        stateDecl.append("    }\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// Per-variable metadata\n");
        stateDecl.append("struct  VarMeta{\n");
        stateDecl.append("    Epoch W;\n");
        stateDecl.append("    Epoch R_epoch;\n");
        stateDecl.append("    VectorClock R_vc;\n");
        stateDecl.append("    bool read_is_vc;\n");
        stateDecl.append("    VarMeta() : read_is_vc(false) {}\n");
        stateDecl.append("};\n\n");

        stateDecl.append("// Per-lock metadata\n");
        stateDecl.append("struct  LockMeta{\n");
        stateDecl.append("    VectorClock vc;   /* Hl: HB time of last rel(l) */\n");
        stateDecl.append("    VectorClock pvc;  /* Pl: WCP time of last rel(l) — Pt of the releaser, local clock NOT included (PLDI'17 Alg.1 line 9) */\n");
        stateDecl.append("};\n\n");

        // WCP: one held critical-section frame (acquire .. matching release)
        stateDecl.append("/* WCP: one held critical-section frame (acquire..release) */\n");
        stateDecl.append("struct HeldCS {\n");
        stateDecl.append("    void* lock;\n");
        stateDecl.append("    std::set<void*> R;   /* vars read inside this CS */\n");
        stateDecl.append("    std::set<void*> W;   /* vars written inside this CS */\n");
        stateDecl.append("};\n\n");

        stateDecl.append("/* ------ Per-thread state ------ */\n");
        stateDecl.append("struct  ThreadStateRac{\n");
        stateDecl.append("    int tid;\n");
        stateDecl.append("    VectorClock vc;    /* Ht: HB clock (joined at acquire, published at release) */\n");
        stateDecl.append("    VectorClock pvc;   /* Pt: WCP-predecessor clock (Alg.1 lines 2,4-6,11,12) */\n");
        stateDecl.append("    std::vector<HeldCS> held; /* held critical sections, innermost last */\n");
        stateDecl.append("    pthread_t ptid;\n");
        stateDecl.append("};\n\n");




        // Candidate match (Fix #3: multiple candidates, Fix #5: global)
        stateDecl.append("// A single partial match candidate\n");
        stateDecl.append("typedef struct {\n");
        stateDecl.append("    int matched_pos;\n");
        stateDecl.append("    RVC_VectorClock matched_vcs[RVC_PATTERN_LEN];\n");
        stateDecl.append("    void* matched_addrs[RVC_PATTERN_LEN];\n");
        stateDecl.append("    int matched_types[RVC_PATTERN_LEN];\n");
        stateDecl.append("    char* matched_locs[RVC_PATTERN_LEN];\n");
        stateDecl.append("} RVC_Candidate;\n\n");

        // Event log entry for backward (predictive) matching
        stateDecl.append("// Event log entry for backward matching\n");
        stateDecl.append("typedef struct {\n");
        stateDecl.append("    int event_type;\n");
        stateDecl.append("    void* addr;\n");
        stateDecl.append("    RVC_VectorClock vc;\n");
        stateDecl.append("    char* loc;\n");
        stateDecl.append("} RVC_EventLogEntry;\n\n");

        // Global monitor
        stateDecl.append("// Global Pattern Monitor\n");
        stateDecl.append("typedef struct {\n");
        stateDecl.append("    int pattern_events[RVC_PATTERN_LEN];\n");
        stateDecl.append("    RVC_VectorClock thread_vcs[RVC_MAX_THREADS];\n");
        stateDecl.append("    RVC_Candidate candidates[RVC_MAX_CANDIDATES];\n");
        stateDecl.append("    int candidate_count;\n");
        stateDecl.append("    void* lock_keys[RVC_MAX_ADDR_SLOTS];\n");
        stateDecl.append("    RVC_VectorClock lock_vcs[RVC_MAX_ADDR_SLOTS];\n");
        stateDecl.append("    int lock_count;\n");
        stateDecl.append("    void* var_keys[RVC_MAX_ADDR_SLOTS];\n");
        stateDecl.append("    RVC_VectorClock var_vcs[RVC_MAX_ADDR_SLOTS];\n");
        stateDecl.append("    int var_count;\n");
        stateDecl.append("    pthread_t thread_ids[RVC_MAX_THREADS];\n");
        stateDecl.append("    int thread_count;\n");
        stateDecl.append("    int violation_detected;\n");
        stateDecl.append("    // Event log for backward matching\n");
        stateDecl.append("    RVC_EventLogEntry event_log[RVC_MAX_EVENTS];\n");
        stateDecl.append("    int event_log_count;\n");
        stateDecl.append("    // Thread create HB transfer\n");
        stateDecl.append("    pthread_t created_thread_ids[RVC_MAX_THREADS];\n");
        stateDecl.append("    RVC_VectorClock created_thread_vcs[RVC_MAX_THREADS];\n");
        stateDecl.append("    int created_count;\n");
        stateDecl.append("} RVC_PatternMonitor;\n\n");

        stateDecl.append("static RVC_PatternMonitor __rvc_pattern_monitor;\n");
        stateDecl.append("static int __rvc_pattern_initialized = 0;\n\n");

        stateDecl.append("static int __rvc_pattern_events[RVC_PATTERN_LEN] = {" + patternArrayInit.toString() + "};\n\n");


        //****deadlock global state */
        stateDecl.append("// *** deadlock global state\n");
        stateDecl.append("static std::mutex       g_spd_tid_mtx;\n");
        stateDecl.append("static std::mutex       g_spd_mtx;\n");
        stateDecl.append("static SPDOnlineState g_spd;\n");



        stateDecl.append("//*** RaceHB global state\n");

        stateDecl.append("static std::mutex g_tid_mtx;       /* protects tid assignment */\n");
        stateDecl.append("static int g_next_tid = 0;         /* next available thread index */\n");
        stateDecl.append("static int g_num_threads = 0;      /* current total thread count */\n");
        stateDecl.append("static std::mutex g_ts_map_mtx;\n");
        stateDecl.append("static std::unordered_map<unsigned long, ThreadStateRac*> g_ts_map;\n");

        stateDecl.append("static std::mutex g_var_mtx;\n");
        stateDecl.append("static std::unordered_map<void*, VarMeta> g_var_meta;\n");
        stateDecl.append("static std::mutex g_lock_mtx;\n");
        stateDecl.append("static std::unordered_map<void*, LockMeta> g_lock_meta;\n");

        // WCP (PLDI'17 "Dynamic Race Prediction in Linear Time"):
        //   Acq_l(t) / Rel_l(t): per (lock, thread) FIFO queues of C-times of
        //     acq(l) by other threads / H-times of rel(l) by other threads
        //     (Alg.1 lines 3 & 10; rule (b)).
        //   Lr_{l,x} / Lw_{l,x}: join of H-times of all rel(l) whose critical
        //     section contained a r(x) / w(x) (Alg.1 lines 7-8; rule (a)).
        // All guarded by g_lock_mtx together with LockMeta.
        stateDecl.append("static std::map<std::pair<void*,int>, std::deque<VectorClock>> g_wcp_acq_q;\n");
        stateDecl.append("static std::map<std::pair<void*,int>, std::deque<VectorClock>> g_wcp_rel_q;\n");
        stateDecl.append("static std::map<std::pair<void*,void*>, VectorClock> g_wcp_Lr;\n");
        stateDecl.append("static std::map<std::pair<void*,void*>, VectorClock> g_wcp_Lw;\n");
        stateDecl.append("static std::mutex g_report_mtx;\n");
        stateDecl.append("static std::set<std::tuple<void*, int, std::string>> g_reported;\n");

        // concurrent-rv per-detector enable flags + setters. The plugin injects
        // calls to __RVC_set_deadlock / __RVC_set_datarace into main based on
        // -frv-deadlock / -frv-datarace; every detector handler early-returns
        // unless its flag is set, so the two detectors are independently
        // toggleable. extern "C" so the plugin-synthesized call sites resolve.
        stateDecl.append("extern \"C\" int __crv_enable_deadlock = 0;\n");
        stateDecl.append("extern \"C\" int __crv_enable_datarace = 0;\n");
        stateDecl.append("extern \"C\" void __RVC_set_deadlock(pthread_t tid) { (void)tid; __crv_enable_deadlock = 1; }\n");
        stateDecl.append("extern \"C\" void __RVC_set_datarace(pthread_t tid) { (void)tid; __crv_enable_datarace = 1; }\n\n");

        result.setProperty("state declaration", stateDecl.toString());

        // ==================== Header declarations ====================
        StringBuilder headerDecs = new StringBuilder();
        headerDecs.append("void __rvc_pattern_init(void);\n");
        headerDecs.append("int __rvc_pattern_get_thread_index(pthread_t tid);\n");
        headerDecs.append("void __rvc_pattern_event(int event_type, void* addr, char* loc);\n");
        headerDecs.append("void __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc);\n");
        headerDecs.append("void __rvc_pattern_report(void);\n");
        headerDecs.append("void __rvc_concurrent_init(pthread_t tid);\n");
        for (String eventName : allEvents) {
            headerDecs.append("void\n");
            String constEventName = rvcPrefix + specName + eventName;
            if (eventName.equals("wait")) {
                headerDecs.append(constEventName + "(pthread_t tid, void* addr, void* mutex_addr, char* loc);\n");
            } else {
                headerDecs.append(constEventName + "(pthread_t tid, void* addr, char* loc);\n");
            }
        }


        // `acquire` callback: emitted alongside the built-in lock event so the
        // KnitC instrumentation can hook "right after a lock acquisition" with the
        // same (tid, addr, loc) signature. It is intentionally NOT part of the
        // event/VC machinery above — it is a plain observation callback. The body
        // is a printf stub; replace it with real acquire semantics as needed.
        headerDecs.append("void\n");
        headerDecs.append(rvcPrefix + specName + "acquire(pthread_t tid, void* addr, char* loc);\n");
        headerDecs.append("void\n");
        headerDecs.append(rvcPrefix + specName + "mem_alloc(pthread_t tid, void* base, unsigned long size);\n");

        result.setProperty("header declarations", headerDecs.toString());

        // ==================== Event functions implementation ====================
        StringBuilder e = new StringBuilder();

        // VC operations
        e.append("// Vector Clock operations\n");
        e.append("static void rvc_vc_zero(RVC_VectorClock* vc) {\n");
        e.append("    memset(vc->clocks, 0, sizeof(vc->clocks));\n");
        e.append("}\n\n");

        e.append("static void rvc_vc_copy(RVC_VectorClock* dst, const RVC_VectorClock* src) {\n");
        e.append("    memcpy(dst, src, sizeof(RVC_VectorClock));\n");
        e.append("}\n\n");

        e.append("static void rvc_vc_merge(RVC_VectorClock* dst, const RVC_VectorClock* src) {\n");
        e.append("    for (int i = 0; i < RVC_MAX_THREADS; i++) {\n");
        e.append("        if (src->clocks[i] > dst->clocks[i])\n");
        e.append("            dst->clocks[i] = src->clocks[i];\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("static void rvc_vc_increment(RVC_VectorClock* vc, int tid) {\n");
        e.append("    vc->clocks[tid]++;\n");
        e.append("}\n\n");

        e.append("// Returns 1 if vc1 happens-before vc2 (vc1 < vc2)\n");
        e.append("static int rvc_vc_happens_before(const RVC_VectorClock* vc1, const RVC_VectorClock* vc2) {\n");
        e.append("    int some_lt = 0;\n");
        e.append("    for (int i = 0; i < RVC_MAX_THREADS; i++) {\n");
        e.append("        if (vc1->clocks[i] > vc2->clocks[i]) return 0;\n");
        e.append("        if (vc1->clocks[i] < vc2->clocks[i]) some_lt = 1;\n");
        e.append("    }\n");
        e.append("    return some_lt;\n");
        e.append("}\n\n");

        // Thread index (Fix #5: no per-thread state init needed)
        e.append("int __rvc_pattern_get_thread_index(pthread_t tid) {\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    for (int i = 0; i < mon->thread_count; i++) {\n");
        e.append("        if (pthread_equal(mon->thread_ids[i], tid)) return i;\n");
        e.append("    }\n");
        e.append("    if (mon->thread_count >= RVC_MAX_THREADS) return -1;\n");
        e.append("    int idx = mon->thread_count++;\n");
        e.append("    mon->thread_ids[idx] = tid;\n");
        e.append("    rvc_vc_zero(&mon->thread_vcs[idx]);\n");
        // Inherit parent's VC from thread_create (happens-before edge)
        e.append("    for (int i = 0; i < mon->created_count; i++) {\n");
        e.append("        if (pthread_equal(mon->created_thread_ids[i], tid)) {\n");
        e.append("            rvc_vc_merge(&mon->thread_vcs[idx], &mon->created_thread_vcs[i]);\n");
        e.append("            break;\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    return idx;\n");
        e.append("}\n\n");

        // Lock VC lookup
        e.append("static RVC_VectorClock* rvc_get_lock_vc(void* lock_addr) {\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    for (int i = 0; i < mon->lock_count; i++) {\n");
        e.append("        if (mon->lock_keys[i] == lock_addr) return &mon->lock_vcs[i];\n");
        e.append("    }\n");
        e.append("    if (mon->lock_count >= RVC_MAX_ADDR_SLOTS) return NULL;\n");
        e.append("    int idx = mon->lock_count++;\n");
        e.append("    mon->lock_keys[idx] = lock_addr;\n");
        e.append("    rvc_vc_zero(&mon->lock_vcs[idx]);\n");
        e.append("    return &mon->lock_vcs[idx];\n");
        e.append("}\n\n");

        // Variable VC lookup
        e.append("static RVC_VectorClock* rvc_get_var_vc(void* addr) {\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    for (int i = 0; i < mon->var_count; i++) {\n");
        e.append("        if (mon->var_keys[i] == addr) return &mon->var_vcs[i];\n");
        e.append("    }\n");
        e.append("    if (mon->var_count >= RVC_MAX_ADDR_SLOTS) return NULL;\n");
        e.append("    int idx = mon->var_count++;\n");
        e.append("    mon->var_keys[idx] = addr;\n");
        e.append("    rvc_vc_zero(&mon->var_vcs[idx]);\n");
        e.append("    return &mon->var_vcs[idx];\n");
        e.append("}\n\n");

        // Init
        e.append("void __rvc_pattern_init(void) {\n");
        e.append("    if (__rvc_pattern_initialized) return;\n");
        e.append("    __rvc_pattern_initialized = 1;\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    memset(mon, 0, sizeof(RVC_PatternMonitor));\n");
        e.append("    memcpy(mon->pattern_events, __rvc_pattern_events, sizeof(int) * RVC_PATTERN_LEN);\n");
        e.append("}\n\n");

        // Concurrent init — called automatically at program start
        e.append("void __RVC_RaceHB_parentinit(pthread_t parent_tid);\n");
        e.append("void __RVC_SPD_init(pthread_t main_tid);\n");
        e.append("void __rvc_concurrent_init(pthread_t tid) {\n");
        e.append("    (void)tid;\n");
        e.append("    printf(\"[RVC] Concurrent monitoring initialized (main tid=%lu).\\n\", (unsigned long)tid);\n");
        e.append("    __RVC_SPD_init(tid);\n");
        e.append("    __RVC_RaceHB_parentinit(tid);\n");
        e.append("    __rvc_pattern_init();\n");
        e.append("}\n\n");

        // ==================== Extract match handler from .mop spec ====================
        String matchActionCode = null;
        if (cSpec != null && cSpec.getHandlers() != null) {
            matchActionCode = cSpec.getHandlers().get("match");
        }
        if (matchActionCode == null) matchActionCode = "";
        String processedMatchAction = matchActionCode
                .replace("__RESET", rvcPrefix + specName + "reset()");

        // ==================== Backward matching functions ====================
        // Recursive helper: fill remaining pattern positions from event log
        e.append("static void __rvc_backward_fill(RVC_PatternMonitor* mon,\n");
        e.append("                                int* chosen, RVC_VectorClock** pos_vcs,\n");
        e.append("                                int pos, void* addr, char* loc,\n");
        e.append("                                RVC_VectorClock* event_vc, int cur_log_idx) {\n");
        e.append("    if (mon->violation_detected) return;\n");
        e.append("    while (pos < RVC_PATTERN_LEN && chosen[pos] >= 0) pos++;\n");
        e.append("    if (pos >= RVC_PATTERN_LEN) {\n");
        e.append("        for (int k = 1; k < RVC_PATTERN_LEN; k++) {\n");
        e.append("            if (rvc_vc_happens_before(pos_vcs[k], pos_vcs[k-1])) return;\n");
        e.append("        }\n");
        e.append("        mon->violation_detected = 1;\n");
        // Report using match handler (same as forward report)
        e.append("        printf(\"Pattern matched events (predictive):\\n\");\n");
        for (int pi = 0; pi < patternEvents.size(); pi++) {
            e.append("        printf(\"  " + patternEvents.get(pi)
                    + " at loc=%s\\n\", mon->event_log[chosen[" + pi + "]].loc);\n");
        }
        e.append("        char* loc = mon->event_log[chosen[RVC_PATTERN_LEN - 1]].loc;\n");
        e.append("        (void)loc;\n");
        if (processedMatchAction.trim().length() > 0) {
            for (String line : processedMatchAction.split("\n")) {
                e.append("        " + line + "\n");
            }
        }
        e.append("        return;\n");
        e.append("    }\n");
        e.append("    for (int i = 0; i < cur_log_idx && !mon->violation_detected; i++) {\n");
        e.append("        int used = 0;\n");
        e.append("        for (int k = 0; k < RVC_PATTERN_LEN; k++) {\n");
        e.append("            if (chosen[k] == i) { used = 1; break; }\n");
        e.append("        }\n");
        e.append("        if (used) continue;\n");
        e.append("        if (mon->event_log[i].event_type != mon->pattern_events[pos]) continue;\n");
        e.append("        if (mon->event_log[i].addr != addr) continue;\n");
        e.append("        chosen[pos] = i;\n");
        e.append("        pos_vcs[pos] = &mon->event_log[i].vc;\n");
        e.append("        __rvc_backward_fill(mon, chosen, pos_vcs, pos + 1, addr, loc, event_vc, cur_log_idx);\n");
        e.append("    }\n");
        e.append("    chosen[pos] = -1;\n");
        e.append("}\n\n");

        // Backward check entry point
        e.append("static void __rvc_backward_check(RVC_PatternMonitor* mon,\n");
        e.append("                                 int event_type, void* addr, char* loc,\n");
        e.append("                                 RVC_VectorClock* event_vc) {\n");
        e.append("    if (mon->violation_detected || mon->event_log_count == 0) return;\n");
        e.append("    int cur_log_idx = mon->event_log_count - 1;\n");
        e.append("    int chosen[RVC_PATTERN_LEN];\n");
        e.append("    RVC_VectorClock* pos_vcs[RVC_PATTERN_LEN];\n");
        e.append("    for (int trigger = 0; trigger < RVC_PATTERN_LEN && !mon->violation_detected; trigger++) {\n");
        e.append("        if (mon->pattern_events[trigger] != event_type) continue;\n");
        e.append("        memset(chosen, -1, sizeof(chosen));\n");
        e.append("        chosen[trigger] = cur_log_idx;\n");
        e.append("        pos_vcs[trigger] = event_vc;\n");
        e.append("        __rvc_backward_fill(mon, chosen, pos_vcs, 0, addr, loc, event_vc, cur_log_idx);\n");
        e.append("    }\n");
        e.append("}\n\n");

        // ==================== Core event handler ====================
        // Fix #5: global candidate list, Fix #3: multi-candidate,
        // Fix #4: address check, strict independence (concurrent only)
        e.append("void __rvc_pattern_event(int event_type, void* addr, char* loc) {\n");
        e.append("    if (!__rvc_pattern_initialized) __rvc_pattern_init();\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    pthread_t tid = pthread_self();\n");
        e.append("    int t = __rvc_pattern_get_thread_index(tid);\n");
        e.append("    if (t < 0) return;\n\n");

        e.append("    RVC_VectorClock* tvc = &mon->thread_vcs[t];\n");
        e.append("    int category = (event_type < (int)(sizeof(__rvc_event_vc_category)/sizeof(int)))\n");
        e.append("                  ? __rvc_event_vc_category[event_type] : 0;\n\n");

        // Step 1: VC update
        e.append("    RVC_VectorClock event_vc;\n");
        e.append("    rvc_vc_copy(&event_vc, tvc);\n\n");

        e.append("    switch (category) {\n");
        e.append("    case 1:\n");
        e.append("        if (addr != NULL) {\n");
        e.append("            RVC_VectorClock* lock_vc = rvc_get_lock_vc(addr);\n");
        e.append("            if (lock_vc) rvc_vc_merge(&event_vc, lock_vc);\n");
        e.append("        }\n");
        e.append("        break;\n");
        e.append("    case 3:\n");
        e.append("        if (addr != NULL) {\n");
        e.append("            RVC_VectorClock* var_vc = rvc_get_var_vc(addr);\n");
        e.append("            if (var_vc) rvc_vc_merge(&event_vc, var_vc);\n");
        e.append("        }\n");
        e.append("        break;\n");
        e.append("    case 4: break;\n");
        e.append("    default: break;\n");
        e.append("    }\n\n");

        e.append("    rvc_vc_increment(&event_vc, t);\n\n");

        e.append("    switch (category) {\n");
        e.append("    case 2:\n");
        e.append("        if (addr != NULL) {\n");
        e.append("            RVC_VectorClock* lock_vc = rvc_get_lock_vc(addr);\n");
        e.append("            if (lock_vc) rvc_vc_copy(lock_vc, &event_vc);\n");
        e.append("        }\n");
        e.append("        break;\n");
        e.append("    case 4:\n");
        e.append("        if (addr != NULL) {\n");
        e.append("            RVC_VectorClock* var_vc = rvc_get_var_vc(addr);\n");
        e.append("            if (var_vc) rvc_vc_copy(var_vc, &event_vc);\n");
        e.append("        }\n");
        e.append("        break;\n");
        e.append("    default: break;\n");
        e.append("    }\n\n");

        e.append("    rvc_vc_copy(tvc, &event_vc);\n\n");

        // Step 2: Multi-candidate pattern matching
        e.append("    int old_count = mon->candidate_count;\n\n");

        e.append("    for (int ci = old_count - 1; ci >= 0; ci--) {\n");
        e.append("        RVC_Candidate* c = &mon->candidates[ci];\n");
        e.append("        if (c->matched_pos >= RVC_PATTERN_LEN) continue;\n\n");

        e.append("        int next_pos = c->matched_pos;\n");
        e.append("        int next_event = mon->pattern_events[next_pos];\n");
        e.append("        if (next_event != event_type) continue;\n\n");

        // Fix #4: address consistency
        e.append("        if (next_pos > 0 && c->matched_addrs[0] != addr) continue;\n\n");

        // Predictive independence: reject only if new event MUST come before previous
        // (event_vc HB prev_vc). Allow prev_vc HB event_vc (natural ordering matches pattern)
        // and concurrent events (can be reordered to match pattern).
        e.append("        if (next_pos > 0) {\n");
        e.append("            RVC_VectorClock* prev_vc = &c->matched_vcs[next_pos - 1];\n");
        e.append("            if (rvc_vc_happens_before(&event_vc, prev_vc))\n");
        e.append("                continue;\n");
        e.append("        }\n\n");

        // Fork or extend
        e.append("        int should_create_new = (next_pos > 0);\n");
        e.append("        if (should_create_new && mon->candidate_count >= RVC_MAX_CANDIDATES)\n");
        e.append("            continue;\n\n");

        e.append("        RVC_Candidate* target;\n");
        e.append("        if (should_create_new) {\n");
        e.append("            target = &mon->candidates[mon->candidate_count];\n");
        e.append("            *target = *c;\n");
        e.append("            mon->candidate_count++;\n");
        e.append("        } else {\n");
        e.append("            target = c;\n");
        e.append("        }\n\n");

        e.append("        rvc_vc_copy(&target->matched_vcs[next_pos], &event_vc);\n");
        e.append("        target->matched_addrs[next_pos] = addr;\n");
        e.append("        target->matched_types[next_pos] = event_type;\n");
        e.append("        target->matched_locs[next_pos] = loc;\n");
        e.append("        target->matched_pos++;\n\n");

        e.append("        if (target->matched_pos >= RVC_PATTERN_LEN) {\n");
        e.append("            mon->violation_detected = 1;\n");
        e.append("            __rvc_pattern_report();\n");
        e.append("        }\n");
        e.append("    }\n\n");

        // Start new candidate for position 0
        e.append("    if (mon->pattern_events[0] == event_type) {\n");
        e.append("        if (mon->candidate_count < RVC_MAX_CANDIDATES) {\n");
        e.append("            RVC_Candidate* c = &mon->candidates[mon->candidate_count++];\n");
        e.append("            c->matched_pos = 0;\n");
        e.append("            rvc_vc_copy(&c->matched_vcs[0], &event_vc);\n");
        e.append("            c->matched_addrs[0] = addr;\n");
        e.append("            c->matched_types[0] = event_type;\n");
        e.append("            c->matched_locs[0] = loc;\n");
        e.append("            c->matched_pos = 1;\n\n");
        e.append("            if (c->matched_pos >= RVC_PATTERN_LEN) {\n");
        e.append("                mon->violation_detected = 1;\n");
        e.append("                __rvc_pattern_report();\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("    }\n\n");
        // Log event for backward (predictive) matching
        e.append("    // Event logging for POPL24 predictive matching\n");
        e.append("    if (mon->event_log_count < RVC_MAX_EVENTS) {\n");
        e.append("        RVC_EventLogEntry* entry = &mon->event_log[mon->event_log_count];\n");
        e.append("        entry->event_type = event_type;\n");
        e.append("        entry->addr = addr;\n");
        e.append("        rvc_vc_copy(&entry->vc, &event_vc);\n");
        e.append("        entry->loc = loc;\n");
        e.append("        mon->event_log_count++;\n");
        e.append("    }\n\n");
        // Backward check: try to complete patterns using logged events
        e.append("    __rvc_backward_check(mon, event_type, addr, loc, &event_vc);\n");
        e.append("}\n\n");


        // ==================== Core deadlock handler ====================
        e.append("   // --- 线程查询 ---\n");
        e.append("int spd_ensure_registered(pthread_t pt) {\n");
        e.append("    unsigned long key = (unsigned long)pt;\n");
        e.append("    while (true) {\n");
        e.append("        {\n");
        e.append("            std::lock_guard<std::mutex> lk(g_spd_tid_mtx);\n");
        e.append("            auto it = g_spd.tid_map.find(key);\n");
        e.append("            if (it != g_spd.tid_map.end()) return it->second;\n");
        e.append("        }\n");
        e.append("        std::this_thread::yield();\n");
        e.append("    }\n\n");
        e.append("}\n\n");


        e.append("DeadVC spd_comp_closure_locked(DeadVC T) {\n");
        e.append("    bool changed = true;\n");
        e.append("    while (changed) {\n");
        e.append("        changed = false;\n");
        e.append("        for (void* lock : g_spd.all_locks) {\n");
        e.append("            std::vector<std::pair<int, const SPD_CSEntry*>> found;\n");
        e.append("            for (int t = 0; t < g_spd_next_tid.load(); ++t) {\n");
        e.append("                std::pair<int,void*> key = std::make_pair(t, lock);\n");
        e.append("                auto it = g_spd.cshist.find(key);\n");
        e.append("                if (it == g_spd.cshist.end()) continue;\n");
        e.append("                auto& q = it->second;\n");
        e.append("                /* Stateless binary search (was: shared incremental cs_ptr).\n");
        e.append("                 * C_acq snapshots within one (t,l) deque are monotone\n");
        e.append("                 * non-decreasing (thread clocks only grow), so the entries\n");
        e.append("                 * covered by T (C_acq <= T) form a prefix; binary-search its\n");
        e.append("                 * length, O(log n), no cross-call state. The old shared\n");
        e.append("                 * pointer was advanced by ALL closure callers (every\n");
        e.append("                 * size-2 pattern's I and every size-N patstate's I) whose\n");
        e.append("                 * T are NOT mutually monotone: a large-T caller pushed the\n");
        e.append("                 * pointer past entries a later small-T caller had not\n");
        e.append("                 * covered, corrupting its closure in both directions\n");
        e.append("                 * (joining uncovered C_rel -> closure too large / skipped\n");
        e.append("                 * covered entries -> closure too small). */\n");
        e.append("                size_t lo = 0, hi = q.size();\n");
        e.append("                while (lo < hi) {\n");
        e.append("                    size_t mid = lo + (hi - lo) / 2;\n");
        e.append("                    if (q[mid].C_acq.leq(T)) lo = mid + 1;\n");
        e.append("                    else hi = mid;\n");
        e.append("                }\n");
        e.append("                if (lo > 0) found.emplace_back(t, &q[lo-1]);\n");
        e.append("            }\n");
        e.append("            if (found.empty()) continue;\n");
        e.append("            const SPD_CSEntry* e_star = nullptr;\n");
        e.append("            uint64_t maxg = 0;\n");
        e.append("            for (auto& pr : found)\n");
        e.append("                if (!e_star || pr.second->gen > maxg) { e_star = pr.second; maxg = pr.second->gen; }\n");
        e.append("            for (auto& pr : found) {\n");
        e.append("                if (pr.second == e_star || !pr.second->has_rel) continue;\n");
        e.append("                std::vector<unsigned> old = T.clock;\n");
        e.append("                T.join(pr.second->C_rel);\n");
        e.append("                if (T.clock != old) changed = true;\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    return T;\n");
        e.append("}\n\n");

        e.append("SPD_CheckRes spd_check_locked(int u, void* lp, int t, void* l, DeadVC I_in) {\n");
        e.append("    SPD_Pattern4 pat{u, lp, t, l};\n");
        e.append("    auto it = g_spd.acqhist.find(std::make_tuple(u, lp, l));\n");
        e.append("    if (it == g_spd.acqhist.end()) return {false, std::move(I_in), 0};\n");
        e.append("    auto& q = it->second;\n");
        e.append("    size_t& ptr = g_spd.acq_ptr[pat];\n");
        e.append("    while (ptr < q.size()) {\n");
        e.append("        const SPD_AcqEntry& e = q[ptr];\n");
        e.append("        I_in.join(e.C_pred);\n");
        e.append("        I_in = spd_comp_closure_locked(std::move(I_in));\n");
        e.append("        if (!e.C_acq.leq(I_in))\n");
        e.append("            return {true, std::move(I_in), e.gen};\n");
        e.append("        ++ptr;\n");
        e.append("    }\n");
        e.append("    return {false, std::move(I_in), 0};\n");
        e.append("}\n\n");

        e.append("void spd_print_deadlock(int ta, void* la, int tb, void* lb, const char* loc) {\n");
        e.append("    printf(\"======================================\\n\");\n");
        e.append("    printf(\"[RVC-Deadlock] SYNC-PRESERVING DEADLOCK PREDICTED (size-2)\\n\");\n");
        e.append("    printf(\"  Thread %d waits for lock %p\\n\", ta, la);\n");
        e.append("    printf(\"  Thread %d waits for lock %p\\n\", tb, lb);\n");
        e.append("    if (loc) printf(\"  observed at %s\\n\", loc);\n");
        e.append("    printf(\"======================================\\n\");\n");
        e.append("    fflush(stdout);\n");
        e.append("}\n\n");

        // ==================== size-N abstract-pattern deadlock ====================
        // 参考 PLDI'23 SDP §4.4: abstract acquire ⟨t,l,L⟩ 的 F 序列 + Algorithm 2 在线验证.
        // 锁依赖边 x->y ⟺ 存在 abstract acquire ⟨t,y,L⟩ 且 x∈L (有人持 x 获 y).
        e.append("// DFS 从 cur 沿 lockdep 找回 target 的路径; path=[start..cur], 闭合边 cur->target.\n");
        e.append("static void spd_dfs_cycles(void* cur, void* target, std::vector<void*>& path,\n");
        e.append("                           std::set<void*>& visited,\n");
        e.append("                           std::vector<std::vector<void*>>& out) {\n");
        e.append("    if ((int)path.size() >= g_spd_max_cycle) return;\n");
        e.append("    auto it = g_spd.lockdep.find(cur);\n");
        e.append("    if (it == g_spd.lockdep.end()) return;\n");
        e.append("    for (void* nxt : it->second) {\n");
        e.append("        if (nxt == target) {\n");
        e.append("            if (path.size() >= 2) out.push_back(path);   // 环长 = path.size()+1 >= 3\n");
        e.append("            continue;\n");
        e.append("        }\n");
        e.append("        if (visited.count(nxt)) continue;\n");
        e.append("        visited.insert(nxt);\n");
        e.append("        path.push_back(nxt);\n");
        e.append("        spd_dfs_cycles(nxt, target, path, visited, out);\n");
        e.append("        path.pop_back();\n");
        e.append("        visited.erase(nxt);\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("// 注册 pattern: 环锁序列 path+[lp]; 每条边取最新 abskey; 约束(线程/锁互异, Li 两两不交).\n");
        e.append("static void spd_register_pattern(const std::vector<void*>& path, void* lp) {\n");
        e.append("    std::vector<void*> ring_locks = path;\n");
        e.append("    ring_locks.push_back(lp);\n");
        e.append("    size_t k = ring_locks.size();\n");
        e.append("    if ((int)k < 3 || (int)k > g_spd_max_cycle) return;\n");
        e.append("    std::vector<SPD_AbsKey> ring;\n");
        e.append("    std::set<int> ring_threads;\n");
        e.append("    std::vector<std::set<void*>> ring_Ls;\n");
        e.append("    for (size_t i = 0; i < k; ++i) {\n");
        e.append("        void* x = ring_locks[i];\n");
        e.append("        void* y = ring_locks[(i+1) % k];\n");
        e.append("        SPD_AbsKey best;\n");
        e.append("        uint64_t best_gen = 0; bool found = false;\n");
        e.append("        auto kit = g_spd.lockdep_keys.find(x);\n");
        e.append("        if (kit == g_spd.lockdep_keys.end()) return;\n");
        e.append("        for (const auto& akey : kit->second) {\n");
        e.append("            if (std::get<1>(akey) != y) continue;\n");
        e.append("            auto fit = g_spd.absacq.find(akey);\n");
        e.append("            if (fit == g_spd.absacq.end() || fit->second.empty()) continue;\n");
        e.append("            uint64_t g = fit->second.back().gen;\n");
        e.append("            if (!found || g > best_gen) { found = true; best = akey; best_gen = g; }\n");
        e.append("        }\n");
        e.append("        if (!found) return;\n");
        e.append("        ring.push_back(best);\n");
        e.append("        ring_threads.insert(std::get<0>(best));\n");
        e.append("        ring_Ls.push_back(std::get<2>(best));\n");
        e.append("    }\n");
        e.append("    if (ring_threads.size() != k) return;   // 线程互不相同\n");
        e.append("    for (size_t i = 0; i < k; ++i)           // Li 两两不交 (论文 Dabs 定义)\n");
        e.append("        for (size_t j = i+1; j < k; ++j)\n");
        e.append("            for (void* lx : ring_Ls[i])\n");
        e.append("                if (ring_Ls[j].count(lx)) return;\n");
        e.append("    size_t minpos = 0;                        // 规范化: 旋转到最小地址锁\n");
        e.append("    for (size_t i = 1; i < k; ++i) if (ring_locks[i] < ring_locks[minpos]) minpos = i;\n");
        e.append("    std::vector<void*> pid;\n");
        e.append("    SPD_PatState ps;\n");
        e.append("    for (size_t i = 0; i < k; ++i) {\n");
        e.append("        pid.push_back(ring_locks[(minpos+i)%k]);\n");
        e.append("        ps.ring.push_back(ring[(minpos+i)%k]);\n");
        e.append("    }\n");
        e.append("    if (g_spd.patstate.count(pid)) return;\n");
        e.append("    ps.locks = pid;\n");
        e.append("    ps.ptr.assign(k, 0);\n");
        e.append("    ps.I = DeadVC(g_spd_next_tid.load());\n");
        e.append("    g_spd.patstate[pid] = std::move(ps);\n");
        e.append("}\n\n");

        e.append("static void spd_print_deadlock_N(const SPD_PatState& ps,\n");
        e.append("                               const std::vector<const SPD_AcqEntry*>& ents) {\n");
        e.append("    size_t k = ps.ring.size();\n");
        e.append("    printf(\"======================================\\n\");\n");
        e.append("    printf(\"[RVC-Deadlock] SYNC-PRESERVING DEADLOCK PREDICTED (size-N, k=%zu)\\n\", k);\n");
        e.append("    for (size_t i = 0; i < k; ++i) {\n");
        e.append("        printf(\"  Thread %d waits for lock %p, holding {\", std::get<0>(ps.ring[i]), std::get<1>(ps.ring[i]));\n");
        e.append("        for (void* lx : std::get<2>(ps.ring[i])) printf(\" %p\", lx);\n");
        e.append("        printf(\" }\");\n");
        e.append("        if (ents[i] && ents[i]->loc) printf(\" (at %s)\", ents[i]->loc);\n");
        e.append("        printf(\"\\n\");\n");
        e.append("    }\n");
        e.append("    printf(\"======================================\\n\");\n");
        e.append("    fflush(stdout);\n");
        e.append("}\n\n");

        e.append("// Algorithm 2 在线化: 对每个活跃 pattern 迭代推进指针, 直到报死锁或某 F 耗尽.\n");
        e.append("static void spd_verify_all_patterns() {\n");
        e.append("    for (auto& kv : g_spd.patstate) {\n");
        e.append("        SPD_PatState& ps = kv.second;\n");
        e.append("        if (ps.exhausted || ps.reported) continue;\n");
        e.append("        size_t k = ps.ring.size();\n");
        e.append("        while (true) {\n");
        e.append("            std::vector<const SPD_AcqEntry*> ents(k, nullptr);\n");
        e.append("            DeadVC I = ps.I;\n");
        e.append("            bool lack = false;\n");
        e.append("            for (size_t i = 0; i < k; ++i) {\n");
        e.append("                auto fit = g_spd.absacq.find(ps.ring[i]);\n");
        e.append("                if (fit == g_spd.absacq.end() || ps.ptr[i] >= fit->second.size()) { lack = true; break; }\n");
        e.append("                ents[i] = &fit->second[ps.ptr[i]];\n");
        e.append("                I.join(fit->second[ps.ptr[i]].C_pred);\n");
        e.append("            }\n");
        e.append("            if (lack) { ps.exhausted = true; break; }\n");
        e.append("            I = spd_comp_closure_locked(std::move(I));\n");
        e.append("            ps.I = I;   // Proposition 4.4: 单调复用\n");
        e.append("            bool all_nleq = true;\n");
        e.append("            std::vector<size_t> covered;\n");
        e.append("            for (size_t i = 0; i < k; ++i)\n");
        e.append("                if (ents[i]->C_acq.leq(I)) { all_nleq = false; covered.push_back(i); }\n");
        e.append("            if (all_nleq) {\n");
        e.append("                spd_print_deadlock_N(ps, ents);\n");
        e.append("                ps.reported = true;\n");
        e.append("                break;\n");
        e.append("            }\n");
        e.append("            bool advanced = false;   // Corollary 4.5: 推进被闭包覆盖的指针\n");
        e.append("            for (size_t i : covered) {\n");
        e.append("                auto fit = g_spd.absacq.find(ps.ring[i]);\n");
        e.append("                if (ps.ptr[i] < fit->second.size()) { ps.ptr[i]++; advanced = true; }\n");
        e.append("            }\n");
        e.append("            if (!advanced) { ps.exhausted = true; break; }\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_init(pthread_t main_tid) {\n");
        e.append("    unsigned long key = (unsigned long)main_tid;\n");
        e.append("    int idx;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);\n");
        e.append("        if (g_spd.tid_map.count(key)) return;        // 已注册\n");
        e.append("        idx = g_spd_next_tid.fetch_add(1);\n");
        e.append("        g_spd.tid_map[key] = idx;\n");
        e.append("    }\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    g_spd.C[idx] = DeadVC(g_spd_next_tid.load());\n");
        e.append("    g_spd.held[idx];\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_lock(pthread_t tid, void* l, char* loc) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int t = spd_ensure_registered(tid);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    int n = g_spd_next_tid.load();\n");
        e.append("    g_spd.C[t].resize(n);\n");
        e.append("    // Idempotency guard: in concurrent mode pthread_mutex_lock is wrapped twice\n");
        e.append("    // (built-in sync instrumentation + the user 'lock' event pointcut), so this\n");
        e.append("    // handler fires twice per real acquire. A duplicate call sees the lock already\n");
        e.append("    // in held -- bail before bumping the VC / recording a bogus self-acquire (l==lp)\n");
        e.append("    // that would otherwise cross-match as a size-2 deadlock. (A genuine recursive\n");
        e.append("    // reacquire on a non-recursive mutex is UB anyway.)\n");
        e.append("    if (g_spd.held[t].count(l)) return;\n");
        e.append("\n");
        e.append("    DeadVC C_pred       = g_spd.C[t];\n");
        e.append("    std::set<void*> held_old = g_spd.held[t];\n");
        e.append("    g_spd.C[t][t] += 1;\n");
        e.append("    g_spd.gcnt[l] += 1;\n");
        e.append("    g_spd.held[t].insert(l);\n");
        e.append("    g_spd.all_locks.insert(l);\n");
        e.append("    uint64_t cur_gen = g_spd.gen++;\n");
        e.append("\n");
        e.append("    SPD_CSEntry ce;\n");
        e.append("    ce.gen = cur_gen;\n");
        e.append("    ce.C_acq = g_spd.C[t];\n");
        e.append("    ce.has_rel = false;\n");
        e.append("    g_spd.cshist[std::make_pair(t, l)].push_back(std::move(ce));\n");
        e.append("\n");
        e.append("    for (void* lp : held_old) {\n");
        e.append("        SPD_AcqEntry ae;\n");
        e.append("        ae.C_pred = C_pred;\n");
        e.append("        ae.C_acq = g_spd.C[t];\n");
        e.append("        ae.gen = cur_gen;\n");
        e.append("        ae.loc = loc;\n");
        e.append("        g_spd.acqhist[std::make_tuple(t, l, lp)].push_back(std::move(ae));\n");
        e.append("    }\n");
        e.append("\n");
        e.append("    for (int u = 0; u < g_spd_next_tid.load(); ++u) {\n");
        e.append("        if (u == t) continue;\n");
        e.append("        for (void* lp : held_old) {\n");
        e.append("            SPD_Pattern4 pat{u, lp, t, l};\n");
        e.append("            DeadVC I_in = g_spd.get_I(pat);\n");
        e.append("            I_in.join(C_pred);\n");
        e.append("            SPD_CheckRes r = spd_check_locked(u, lp, t, l, std::move(I_in));\n");
        e.append("            g_spd.I[pat] = std::move(r.I);\n");
        e.append("            if (r.deadlock) {\n");
        e.append("                uint64_t a = cur_gen, b = r.paired_gen;\n");
        e.append("                int ta = t;  void* la = l;\n");
        e.append("                int tb = u;  void* lb = lp;\n");
        e.append("                if (a > b) { uint64_t tg=a; a=b; b=tg; int tt=ta; ta=tb; tb=tt; void* tl=la; la=lb; lb=tl; }\n");
        e.append("                if (g_spd.reported.insert(std::make_pair(a, b)).second) {\n");
        e.append("                    spd_print_deadlock(ta, la, tb, lb, loc);\n");
        e.append("                }\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("\n");
        e.append("    // ---- size-N: 记 abstract acquire + 锁依赖索引 ----\n");
        e.append("    {\n");
        e.append("        SPD_AbsKey akey{t, l, held_old};\n");
        e.append("        SPD_AcqEntry ae2;\n");
        e.append("        ae2.C_pred = C_pred;\n");
        e.append("        ae2.C_acq = g_spd.C[t];\n");
        e.append("        ae2.gen = cur_gen;\n");
        e.append("        ae2.loc = loc;\n");
        e.append("        g_spd.absacq[akey].push_back(std::move(ae2));\n");
        e.append("        for (void* lp : held_old) {\n");
        e.append("            g_spd.lockdep[lp].insert(l);\n");
        e.append("            g_spd.lockdep_keys[lp].insert(akey);\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    // ---- size-N: 以当前 acquire 闭合的环注册 pattern ----\n");
        e.append("    for (void* lp : held_old) {\n");
        e.append("        std::vector<void*> path; path.push_back(l);\n");
        e.append("        std::set<void*> visited; visited.insert(l);\n");
        e.append("        std::vector<std::vector<void*>> cycles;\n");
        e.append("        spd_dfs_cycles(l, lp, path, visited, cycles);\n");
        e.append("        for (auto& cyc : cycles) spd_register_pattern(cyc, lp);\n");
        e.append("    }\n");
        e.append("    // ---- size-N: 主动验证 (设计 b: lock 事件后跑一轮) ----\n");
        e.append("    spd_verify_all_patterns();\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_unlock(pthread_t tid, void* l, char* /*loc*/) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int t = spd_ensure_registered(tid);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    auto it = g_spd.cshist.find(std::make_pair(t, l));\n");
        e.append("    if (it != g_spd.cshist.end() && !it->second.empty()) {\n");
        e.append("        auto& back = it->second.back();\n");
        e.append("        /* Idempotency guard (mirror of the lock-side held guard):\n");
        e.append("         * unlock is double-instrumented (conc-ptm pre-callback + the\n");
        e.append("         * aspect 'unlock after' pointcut). The duplicate fire would bump\n");
        e.append("         * C[t][t] a second time and overwrite back.C_rel with an inflated\n");
        e.append("         * clock, systematically inflating closures I → over-ordering →\n");
        e.append("         * suppressed deadlock predictions. A back entry already marked\n");
        e.append("         * released means this is the duplicate → bail out entirely. */\n");
        e.append("        if (back.has_rel) return;\n");
        e.append("        int n = g_spd_next_tid.load();\n");
        e.append("        g_spd.C[t].resize(n);\n");
        e.append("        g_spd.C[t][t] += 1;\n");
        e.append("        back.has_rel = true;\n");
        e.append("        back.C_rel   = g_spd.C[t];\n");
        e.append("    }\n");
        e.append("    g_spd.held[t].erase(l);\n");
        e.append("    // size-N: unlock 补了 C_rel, 闭包可能变化, 主动验证一轮 (设计 b)\n");
        e.append("    spd_verify_all_patterns();\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_read(pthread_t tid, void* x, char* /*loc*/) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int t = spd_ensure_registered(tid);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    int n = g_spd_next_tid.load();\n");
        e.append("    g_spd.C[t].resize(n);\n");
        e.append("    auto it = g_spd.LW.find(x);\n");
        e.append("    if (it != g_spd.LW.end()) g_spd.C[t].join(it->second);\n");
        e.append("    g_spd.C[t][t] += 1;\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_write(pthread_t tid, void* x, char* /*loc*/) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int t = spd_ensure_registered(tid);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    int n = g_spd_next_tid.load();\n");
        e.append("    g_spd.C[t].resize(n);\n");
        e.append("    g_spd.C[t][t] += 1;\n");
        e.append("    g_spd.LW[x] = g_spd.C[t];\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_create(pthread_t parent, void* child_addr) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int pidx = spd_ensure_registered(parent);\n");
        e.append("    unsigned long child_key = (unsigned long)child_addr;\n");
        e.append("    int cidx;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);\n");
        e.append("        if (g_spd.tid_map.count(child_key)) return;\n");
        e.append("        cidx = g_spd_next_tid.fetch_add(1);\n");
        e.append("        g_spd.tid_map[child_key] = cidx;\n");
        e.append("    }\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    int n = g_spd_next_tid.load();\n");
        e.append("    g_spd.C[pidx].resize(n);\n");
        e.append("    g_spd.C[cidx] = g_spd.C[pidx];\n");
        e.append("    g_spd.C[cidx].resize(n);\n");
        e.append("    g_spd.C[pidx][pidx] += 1;\n");
        e.append("    g_spd.held[cidx];\n");
        e.append("}\n\n");

        e.append("void __RVC_SPD_join(pthread_t tid, void* child_addr) {\n");
        e.append("    if (!__crv_enable_deadlock) return;\n");
        e.append("    int t = spd_ensure_registered(tid);\n");
        e.append("    unsigned long ckey = (unsigned long)child_addr;\n");
        e.append("    int cidx;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_spd_tid_mtx);\n");
        e.append("        auto it = g_spd.tid_map.find(ckey);\n");
        e.append("        if (it == g_spd.tid_map.end()) return;\n");
        e.append("        cidx = it->second;\n");
        e.append("        g_spd.tid_map.erase(it);   // 防 pthread_t 复用(参考 UAF RaceHB join)\n");
        e.append("    }\n");
        e.append("    std::lock_guard<std::mutex> lk(g_spd_mtx);\n");
        e.append("    int n = g_spd_next_tid.load();\n");
        e.append("    g_spd.C[t].resize(n);\n");
        e.append("    g_spd.C[t][t] += 1;\n");
        e.append("    g_spd.C[t].join(g_spd.C[cidx]);\n");
        e.append("    g_spd.C.erase(cidx);     // 清理已结束 child 的状态(pthread_t 可能被复用)\n");
        e.append("    g_spd.held.erase(cidx);\n");
        e.append("}\n\n");


        // ==================== Core RaceHB handler ====================

        e.append("static ThreadStateRac* getTSRac(pthread_t tid) {\n");
        e.append("    unsigned long key = (unsigned long)tid;\n");
        e.append("    while (true) {\n");
        e.append("        {\n");
        e.append("            std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("            auto it = g_ts_map.find(key);\n");
        e.append("            if (it != g_ts_map.end()) {\n");
        e.append("                ThreadStateRac* ts = it->second;\n");
        e.append("                {\n");
        e.append("                    std::lock_guard<std::mutex> lk2(g_tid_mtx);\n");
        e.append("                    if (ts->vc.size() < g_num_threads)\n");
        e.append("                        ts->vc.resize(g_num_threads);\n");
        e.append("                }\n");
        e.append("                return ts;\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("        std::this_thread::yield();\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("/* Look up ThreadStateRac by pthread_t (for join) */\n");
        e.append("static ThreadStateRac* findTS(unsigned long ptid) {\n");
        e.append("    std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("    auto it = g_ts_map.find(ptid);\n");
        e.append("    if (it != g_ts_map.end()) return it->second;\n");
        e.append("    return nullptr;\n");
        e.append("}\n\n");

        e.append("static void reportRace(void* addr, AccessType access, int current_tid, const Epoch& prev_epoch, const char* loc) {\n");
        e.append("/* dedup: don't report same (addr, tid) combination */\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_report_mtx);\n");
        e.append("        auto key = std::make_tuple(addr, current_tid, std::string(loc ? loc : \"\"));\n");
        e.append("        if (g_reported.count(key)) return;\n");
        e.append("        g_reported.insert(key);\n");
        e.append("    }\n");
        e.append("    std::cout << \"======================================\" << std::endl;\n");
        e.append("    std::cout << \"[RVC-Datarace] DATA RACE DETECTED\" << std::endl;\n");
        e.append("    std::cout << \"  Address: \" << addr << std::endl;\n");
        e.append("    std::cout << \"  Current thread \" << current_tid << \" performs \" << (access == ACCESS_READ ? \"READ\" : \"WRITE\") << std::endl;\n");
        e.append("    if (!prev_epoch.isEmpty()) {\n");
        e.append("        std::cout << \"  Conflicting with thread \" << prev_epoch.tid << \" at epoch (\" << prev_epoch.time << \", \" << prev_epoch.tid << \")\" << std::endl;\n");
        e.append("    }\n");
        e.append("    if (loc)\n");
        e.append("        std::cout << \"  Location: \" << loc << std::endl;\n");
        e.append("    std::cout << \"======================================\" << std::endl;\n");
        e.append("}\n\n");

        e.append("//Current epoch of a thread: (C_t[t], t)\n");
        e.append("static Epoch currentEpoch(ThreadStateRac* ts) {\n");
        e.append("    return Epoch(ts->vc[ts->tid], ts->tid);\n");
        e.append("}\n\n");

        // WCP time of the thread's latest event: Ce = Pt[tid := Nt], where
        // Nt = vc[tid] is the local clock (bumped at release events, matching
        // the paper's rule "Nt is incremented before an event iff the previous
        // event in t was a release"). Race checks compare against Ce, not Ht.
        e.append("static VectorClock wcp_C(ThreadStateRac* ts) {\n");
        e.append("    VectorClock c = ts->pvc;\n");
        e.append("    c.resize(g_num_threads);\n");
        e.append("    c[ts->tid] = ts->vc[ts->tid];\n");
        e.append("    return c;\n");
        e.append("}\n\n");

        e.append("static void checkRead(ThreadStateRac* ts, void* addr, const char* loc){\n");
        e.append("    /* WCP (Alg.1 line 11): Pt := Pt ⊔ ⊔_{l∈held} Lw_{l,x} — done BEFORE\n");
        e.append("     * computing the event's WCP time Ce, so the join is reflected in Ce. */\n");
        e.append("    if (!ts->held.empty()) {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        ts->pvc.resize(g_num_threads);\n");
        e.append("        for (auto& f : ts->held) {\n");
        e.append("            auto it = g_wcp_Lw.find(std::make_pair(f.lock, addr));\n");
        e.append("            if (it != g_wcp_Lw.end()) ts->pvc.join(it->second);\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    /* Record the read into every enclosing critical section (for rule (a)) */\n");
        e.append("    for (auto& f : ts->held) f.R.insert(addr);\n");
        e.append("    /* WCP time of this event: Ce = Pt[tid := Nt]; race checks use Ce, not Ht */\n");
        e.append("    VectorClock Ce = wcp_C(ts);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_var_mtx);\n");
        e.append("    VarMeta& meta = g_var_meta[addr];\n");
        e.append("    Epoch cur = currentEpoch(ts);\n");
        e.append("    /* Step 1: check write-read race (WCP-ordered?) */\n");
        e.append("    if (!meta.W.isEmpty() && !Ce.epochHB(meta.W)) {\n");
        e.append("        /* W_x is not WCP-before current thread → race! */\n");
        e.append("        reportRace(addr, ACCESS_READ, ts->tid, meta.W, loc);\n");
        e.append("    }\n");
        e.append("    /* Step 2: update read state */\n");
        e.append("    if (!meta.read_is_vc && meta.R_epoch.isEmpty()) {\n");
        e.append("        /* No previous read: store as epoch */\n");
        e.append("        meta.R_epoch = cur;\n");
        e.append("    } else if (!meta.read_is_vc) {\n");
        e.append("        /* R is an Epoch */\n");
        e.append("        if (meta.R_epoch.tid == ts->tid) {\n");
        e.append("            /* Same thread: just update time */\n");
        e.append("            meta.R_epoch = cur;\n");
        e.append("        } else if (Ce.epochHB(meta.R_epoch)) {\n");
        e.append("            /* Current epoch is WCP-after R_epoch: overwrite with new epoch */\n");
        e.append("            meta.R_epoch = cur;\n");
        e.append("        } else {\n");
        e.append("            /* Different thread, not WCP-ordered: switch to VC */\n");
        e.append("            meta.R_vc = VectorClock(g_num_threads);\n");
        e.append("            meta.R_vc[meta.R_epoch.tid] = meta.R_epoch.time;\n");
        e.append("            meta.R_vc[ts->tid] = cur.time;\n");
        e.append("            meta.read_is_vc = true;\n");
        e.append("        }\n");
        e.append("    } else {\n");
        e.append("        /* R is a VC: update current thread's entry */\n");
        e.append("        meta.R_vc.resize(g_num_threads);\n");
        e.append("        if (meta.R_vc[ts->tid] < cur.time)\n");
        e.append("            meta.R_vc[ts->tid] = cur.time;\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("static void checkWrite(ThreadStateRac* ts, void* addr, const char* loc){\n");
        e.append("    /* WCP (Alg.1 line 12): Pt := Pt ⊔ ⊔_{l∈held} (Lr_{l,x} ⊔ Lw_{l,x}) */\n");
        e.append("    if (!ts->held.empty()) {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        ts->pvc.resize(g_num_threads);\n");
        e.append("        for (auto& f : ts->held) {\n");
        e.append("            auto itr = g_wcp_Lr.find(std::make_pair(f.lock, addr));\n");
        e.append("            if (itr != g_wcp_Lr.end()) ts->pvc.join(itr->second);\n");
        e.append("            auto itw = g_wcp_Lw.find(std::make_pair(f.lock, addr));\n");
        e.append("            if (itw != g_wcp_Lw.end()) ts->pvc.join(itw->second);\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    /* Record the write into every enclosing critical section (for rule (a)) */\n");
        e.append("    for (auto& f : ts->held) f.W.insert(addr);\n");
        e.append("    VectorClock Ce = wcp_C(ts);\n");
        e.append("    std::lock_guard<std::mutex> lk(g_var_mtx);\n");
        e.append("    VarMeta& meta = g_var_meta[addr];\n");
        e.append("    Epoch cur = currentEpoch(ts);\n");
        e.append("    /* Step 1: check write-write race (WCP-ordered?) */\n");
        e.append("    if (!meta.W.isEmpty() && !Ce.epochHB(meta.W)) {\n");
        e.append("        /* W_x is not WCP-before current thread → race! */\n");
        e.append("        reportRace(addr, ACCESS_WRITE, ts->tid, meta.W, loc);\n");
        e.append("    }\n");
        e.append("    /* Step 2: check read-write race */\n");
        e.append("    if (!meta.read_is_vc && !meta.R_epoch.isEmpty()) {\n");
        e.append("        /* R is an Epoch */\n");
        e.append("        if (!Ce.epochHB(meta.R_epoch)) {\n");
        e.append("            /* R_x is not WCP-before current thread → race! */\n");
        e.append("            reportRace(addr, ACCESS_WRITE, ts->tid, meta.R_epoch, loc);\n");
        e.append("        }\n");
        e.append("    } else if (meta.read_is_vc) {\n");
        e.append("        /* R is a VC: check if current thread is not WCP-after all readers */\n");
        e.append("        meta.R_vc.resize(g_num_threads);\n");
        e.append("        for (int i = 0; i < meta.R_vc.size(); i++) {\n");
        e.append("            if (meta.R_vc[i] > 0 && i != ts->tid) {\n");
        e.append("                Epoch read_epoch(meta.R_vc[i], i);\n");
        e.append("                if (!Ce.epochHB(read_epoch)) {\n");
        e.append("                    reportRace(addr, ACCESS_WRITE, ts->tid, read_epoch, loc);\n");
        e.append("                    break;\n");
        e.append("                }\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    /* Step 3: update write state, reset read state */\n");
        e.append("    meta.W = cur;\n");
        e.append("    meta.R_epoch = Epoch();\n");
        e.append("    meta.R_vc = VectorClock();\n");
        e.append("    meta.read_is_vc = false;\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_read(pthread_t tid, void* addr, const char* loc) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    checkRead(ts, addr, loc);\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_write(pthread_t tid, void* addr, const char* loc) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    checkWrite(ts, addr, loc);\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_lock(pthread_t tid, void* lock) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    std::vector<int> other_tids;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("        for (auto& kv : g_ts_map)\n");
        e.append("            if (kv.second->tid != ts->tid) other_tids.push_back(kv.second->tid);\n");
        e.append("    }\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        LockMeta& lmeta = g_lock_meta[lock];\n");
        e.append("        /* Ht := Ht ⊔ Hl (HB) */\n");
        e.append("        lmeta.vc.resize(g_num_threads);\n");
        e.append("        ts->vc.join(lmeta.vc);\n");
        e.append("        /* WCP (Alg.1 line 2): Pt := Pt ⊔ Pl */\n");
        e.append("        lmeta.pvc.resize(g_num_threads);\n");
        e.append("        ts->pvc.join(lmeta.pvc);\n");
        e.append("        /* WCP (Alg.1 line 3): Acq_l(t').Enqueue(Ct) for every other thread t' */\n");
        e.append("        VectorClock Ct = wcp_C(ts);\n");
        e.append("        for (int tp : other_tids)\n");
        e.append("            g_wcp_acq_q[std::make_pair(lock, tp)].push_back(Ct);\n");
        e.append("    }\n");
        e.append("    /* push held-CS frame (innermost last) */\n");
        e.append("    ts->held.push_back(HeldCS{lock, {}, {}});\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_unlock(pthread_t tid, void* lock){\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    /* pop the matching held frame (well-nested locks → innermost match) */\n");
        e.append("    bool have_frame = false;\n");
        e.append("    HeldCS frame;\n");
        e.append("    for (int i = (int)ts->held.size() - 1; i >= 0; --i) {\n");
        e.append("        if (ts->held[i].lock == lock) {\n");
        e.append("            frame = std::move(ts->held[i]);\n");
        e.append("            ts->held.erase(ts->held.begin() + i);\n");
        e.append("            have_frame = true;\n");
        e.append("            break;\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    /* Idempotency guard: unlock is double-instrumented (conc-ptm pre-\n");
        e.append("     * callback before the real pthread_mutex_unlock + the aspect 'unlock\n");
        e.append("     * after' pointcut behind it). The duplicate fire finds no held frame;\n");
        e.append("     * without this guard it would re-run the rule-(b) drain with an\n");
        e.append("     * inflated Ct, enqueue a SECOND rel entry per release (permanently\n");
        e.append("     * skewing the acq/rel FIFO pairing) and double-bump Nt. An unlock\n");
        e.append("     * whose acquire was never observed also lands here; its CS extents\n");
        e.append("     * are unknown, so skipping the release bookkeeping is the safer\n");
        e.append("     * choice anyway. */\n");
        e.append("    if (!have_frame) return;\n");
        e.append("    std::vector<int> other_tids;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("        for (auto& kv : g_ts_map)\n");
        e.append("            if (kv.second->tid != ts->tid) other_tids.push_back(kv.second->tid);\n");
        e.append("    }\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        ts->vc.resize(g_num_threads);\n");
        e.append("        ts->pvc.resize(g_num_threads);\n");
        e.append("        VectorClock Ct = wcp_C(ts);\n");
        e.append("        auto& acq = g_wcp_acq_q[std::make_pair(lock, ts->tid)];\n");
        e.append("        auto& rel = g_wcp_rel_q[std::make_pair(lock, ts->tid)];\n");
        e.append("        /* WCP (Alg.1 lines 4-6, rule (b)): while the oldest acquire by another\n");
        e.append("         * thread is already dominated by our C-time, absorb the HB-time of the\n");
        e.append("         * release paired with it into Pt. */\n");
        e.append("        while (!acq.empty() && acq.front().leq(Ct)) {\n");
        e.append("            acq.pop_front();\n");
        e.append("            if (!rel.empty()) {\n");
        e.append("                ts->pvc.join(rel.front());\n");
        e.append("                rel.pop_front();\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("        /* WCP (Alg.1 lines 7-8, rule (a)): publish Ht into Lr/Lw for every\n");
        e.append("         * variable read/written inside this critical section. */\n");
        e.append("        if (have_frame) {\n");
        e.append("            for (void* x : frame.R) {\n");
        e.append("                VectorClock& v = g_wcp_Lr[std::make_pair(lock, x)];\n");
        e.append("                v.resize(g_num_threads);\n");
        e.append("                v.join(ts->vc);\n");
        e.append("            }\n");
        e.append("            for (void* x : frame.W) {\n");
        e.append("                VectorClock& v = g_wcp_Lw[std::make_pair(lock, x)];\n");
        e.append("                v.resize(g_num_threads);\n");
        e.append("                v.join(ts->vc);\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("        LockMeta& lmeta = g_lock_meta[lock];\n");
        e.append("        /* Hl := Ht (HB publish) */\n");
        e.append("        lmeta.vc = ts->vc;\n");
        e.append("        /* WCP (Alg.1 line 9): Pl := Pt — note Pt, NOT Ct: the releaser's own\n");
        e.append("         * local clock is deliberately NOT published; this is what lets WCP\n");
        e.append("         * see races on plain accesses that HB would order away. */\n");
        e.append("        lmeta.pvc = ts->pvc;\n");
        e.append("        /* WCP (Alg.1 line 10): Rel_l(t').Enqueue(Ht) for every other thread t' */\n");
        e.append("        for (int tp : other_tids)\n");
        e.append("            g_wcp_rel_q[std::make_pair(lock, tp)].push_back(ts->vc);\n");
        e.append("        /* Nt bump (paper: before the next event; doing it here is equivalent) */\n");
        e.append("        ts->vc[ts->tid]++;\n");
        e.append("    }\n");
        e.append("}\n\n");

        // Atomic RMW (e.g. __sync_val_compare_and_swap, __atomic_compare_exchange_n):
        // model as acquire+release on the data address, reusing the lock VC
        // machinery (g_lock_meta keyed by addr). Does NOT call checkRead/checkWrite,
        // so atomic accesses never report races, while still propagating HB for
        // lock-free publication patterns.
        e.append("void __RVC_RaceHB_atomic_rmw(pthread_t tid, void* addr, const char* loc) {\n");
        e.append("    if (!__crv_enable_datarace) return;   /* guard like every other RaceHB handler */\n");
        e.append("    (void)loc;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        LockMeta& lmeta = g_lock_meta[addr];\n");
        e.append("        lmeta.vc.resize(g_num_threads);\n");
        e.append("        ts->vc.join(lmeta.vc);\n");
        e.append("        lmeta.vc = ts->vc;\n");
        e.append("        ts->vc.resize(g_num_threads);\n");
        e.append("        ts->vc[ts->tid]++;\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("/* __sync spinlock primitives (__sync_lock_test_and_set / __sync_lock_release):\n");
        e.append(" * modeled as a LOCK on that address — unlike atomic_rmw (pure WCP, H-only),\n");
        e.append(" * the release side publishes H (own clock INCLUDED) into the P domain so a\n");
        e.append(" * spinlock handoff orders the previous holder's OWN critical-section\n");
        e.append(" * accesses in Ce. Without this, every spinlock-guarded access is reported\n");
        e.append(" * (lock-free-object-pool: 430 FPs). RMW CAS/fetch_* stay pure WCP — that is\n");
        e.append(" * what keeps lost-update defects (rc_lfo_pos_02 Bug A) detectable. */\n");
        e.append("void __RVC_RaceHB_atomic_lock(pthread_t tid, void* addr, const char* loc) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    (void)loc;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_lock_mtx);\n");
        e.append("        LockMeta& lmeta = g_lock_meta[addr];\n");
        e.append("        lmeta.vc.resize(g_num_threads);\n");
        e.append("        lmeta.pvc.resize(g_num_threads);\n");
        e.append("        ts->vc.resize(g_num_threads);\n");
        e.append("        ts->pvc.resize(g_num_threads);\n");
        e.append("        ts->vc.join(lmeta.vc);\n");
        e.append("        ts->pvc.join(lmeta.pvc);\n");
        e.append("        lmeta.vc = ts->vc;\n");
        e.append("        lmeta.pvc = ts->vc;   /* publish H (own clock included) — full barrier view */\n");
        e.append("        ts->vc[ts->tid]++;\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("/* [FIX malloc-reuse FP] A freed-and-reallocated block starts a FRESH object\n");
        e.append(" * lifetime: the stale W/R shadow left by the previous incarnation's\n");
        e.append(" * accesses (ordered only via the ALLOCATOR's internal locks, invisible to\n");
        e.append(" * the monitor) produced false races at the producer's field writes\n");
        e.append(" * (C-Thread-Pool thpool_add_work :206/:207: main writes the re-malloc'd\n");
        e.append(" * job's fields while the shadow still holds a worker's old reads of the\n");
        e.append(" * freed job at the same address). On a malloc-family return, drop the\n");
        e.append(" * variable shadow for [base, base+size). Clocks and Pt are untouched —\n");
        e.append(" * lock/atomic semantics and WCP predictions are unaffected; a\n");
        e.append(" * use-after-free BEFORE reuse keeps its old shadow (still detectable).\n");
        e.append(" * NOTE: linear scan over g_var_meta per allocation — fine at current\n");
        e.append(" * scale (pool-based programs stabilize addresses); revisit if huge. */\n");
        e.append("void __RVC_RaceHB_mem_alloc(pthread_t tid, void* base, unsigned long size) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    (void)tid;\n");
        e.append("    if (base == NULL || size == 0) return;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_var_mtx);\n");
        e.append("        for (auto it = g_var_meta.begin(); it != g_var_meta.end(); ) {\n");
        e.append("            if (it->first >= base && it->first < (void*)((char*)base + size))\n");
        e.append("                it = g_var_meta.erase(it);\n");
        e.append("            else\n");
        e.append("                ++it;\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_parentinit(pthread_t parent_tid) {\n");
        e.append("    printf(\"parents threads vectorclock create, tid=%ld;\\n\", parent_tid);\n");
        e.append("    unsigned long key = (unsigned long)parent_tid;\n");
        e.append("    ThreadStateRac* parent_ts = new ThreadStateRac();\n");
        e.append("    parent_ts->ptid = parent_tid;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_tid_mtx);\n");
        e.append("        parent_ts->tid = g_next_tid++;\n");
        e.append("        g_num_threads = g_next_tid;\n");
        e.append("    }\n");
        e.append("    parent_ts->vc.resize(g_num_threads);\n");
        e.append("    parent_ts->vc[parent_ts->tid] = 1;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("        g_ts_map[key] = parent_ts;\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_create(pthread_t parent_tid, void* child_thread) {\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* parent_ts = getTSRac(parent_tid);\n");
        e.append("    pthread_t child_tid = (pthread_t)(unsigned long)child_thread;\n");
        e.append("    int child_index;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_tid_mtx);\n");
        e.append("        child_index = g_next_tid++;\n");
        e.append("        g_num_threads = g_next_tid;\n");
        e.append("    }\n");
        e.append("    ThreadStateRac* child_ts = new ThreadStateRac();\n");
        e.append("    child_ts->ptid = child_tid;\n");
        e.append("    child_ts->tid = child_index;\n");
        e.append("    parent_ts->vc.resize(g_num_threads);\n");
        e.append("    parent_ts->pvc.resize(g_num_threads);\n");
        e.append("    child_ts->vc = parent_ts->vc;\n");
        e.append("    child_ts->pvc = parent_ts->pvc;   /* WCP: fork also propagates Pt */\n");
        e.append("    /* fork/join is thread-structure-forced order (NOT lock-mediated). The\n");
        e.append("     * WCP paper's formal model has no fork/join events, so propagating bare\n");
        e.append("     * Pt leaves the parent's OWN pre-create writes unordered in the child's\n");
        e.append("     * Ce -> false positives on create-edge-protected code (rc_neg_02). Carry\n");
        e.append("     * the parent's own clock Nt (= vc[tid], pre-bump) into the child's Pt. */\n");
        e.append("    if (parent_ts->vc[parent_ts->tid] > child_ts->pvc[parent_ts->tid])\n");
        e.append("        child_ts->pvc[parent_ts->tid] = parent_ts->vc[parent_ts->tid];\n");
        e.append("    parent_ts->vc[parent_ts->tid]++;\n");
        e.append("    child_ts->vc[child_ts->tid] = 1;\n");
        e.append("    {\n");
        e.append("        std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("        unsigned long key = (unsigned long)child_tid;\n");
        e.append("        g_ts_map[key] = child_ts;\n");
        e.append("    }\n");
        e.append("}\n\n");

        e.append("void __RVC_RaceHB_join(pthread_t tid, void* joined_thread){\n");
        e.append("    if (!__crv_enable_datarace) return;\n");
        e.append("    ThreadStateRac* ts = getTSRac(tid);\n");
        e.append("    unsigned long joined_key = (unsigned long)joined_thread;\n");
        e.append("    ThreadStateRac* joined_ts = findTS(joined_key);\n");
        e.append("    if (joined_ts) {\n");
        e.append("        ts->vc.join(joined_ts->vc);\n");
        e.append("        ts->pvc.resize(g_num_threads);\n");
        e.append("        ts->pvc.join(joined_ts->pvc);   /* WCP: join also propagates Pt */\n");
        e.append("        /* Same as fork: join is thread-structure-forced order, so the child's\n");
        e.append("         * OWN final clock must enter the joiner's Pt, otherwise accesses\n");
        e.append("         * after pthread_join stay unordered w.r.t. the child's last writes\n");
        e.append("         * in Ce -> false positives on join-edge-protected code. */\n");
        e.append("        if (joined_ts->vc[joined_ts->tid] > ts->pvc[joined_ts->tid])\n");
        e.append("            ts->pvc[joined_ts->tid] = joined_ts->vc[joined_ts->tid];\n");
        e.append("        {\n");
        e.append("            std::lock_guard<std::mutex> lk(g_ts_map_mtx);\n");
        e.append("            g_ts_map.erase(joined_key);\n");
        e.append("        }\n");
        e.append("        delete joined_ts;\n");
        e.append("    }\n");
        e.append("}\n\n");

        // Wait-specific event handler: uses mutex_addr for HB tracking
        // Signature: void __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc)
        // For wait, the mutex is the lock that protects the condvar, so we merge its VC
        // then publish the thread VC as if we did unlock(condvar) after acquiring mutex VC
        e.append("void __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc) {\n");
        e.append("    if (!__rvc_pattern_initialized) __rvc_pattern_init();\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    pthread_t tid = pthread_self();\n");
        e.append("    int t = __rvc_pattern_get_thread_index(tid);\n");
        e.append("    if (t < 0) return;\n\n");
        e.append("    RVC_VectorClock* tvc = &mon->thread_vcs[t];\n");
        e.append("    int category = (event_type < (int)(sizeof(__rvc_event_vc_category)/sizeof(int)))\n");
        e.append("                  ? __rvc_event_vc_category[event_type] : 0;\n\n");
        e.append("    RVC_VectorClock event_vc;\n");
        e.append("    rvc_vc_copy(&event_vc, tvc);\n\n");
        // Wait: merge mutex VC (acquire-like) then merge condvar lock VC
        e.append("    if (mutex_addr != NULL) {\n");
        e.append("        RVC_VectorClock* mutex_vc = rvc_get_lock_vc(mutex_addr);\n");
        e.append("        if (mutex_vc) rvc_vc_merge(&event_vc, mutex_vc);\n");
        e.append("    }\n");
        e.append("    if (addr != NULL) {\n");
        e.append("        RVC_VectorClock* cond_vc = rvc_get_lock_vc(addr);\n");
        e.append("        if (cond_vc) rvc_vc_merge(&event_vc, cond_vc);\n");
        e.append("    }\n");
        e.append("    rvc_vc_increment(&event_vc, t);\n\n");
        // Wait publishes its VC (unlock-like on condvar)
        e.append("    if (addr != NULL) {\n");
        e.append("        RVC_VectorClock* cond_vc = rvc_get_lock_vc(addr);\n");
        e.append("        if (cond_vc) rvc_vc_copy(cond_vc, &event_vc);\n");
        e.append("    }\n");
        e.append("    rvc_vc_copy(tvc, &event_vc);\n\n");
        // Pattern matching (same as __rvc_pattern_event)
        e.append("    int old_count = mon->candidate_count;\n");
        e.append("    for (int ci = old_count - 1; ci >= 0; ci--) {\n");
        e.append("        RVC_Candidate* c = &mon->candidates[ci];\n");
        e.append("        if (c->matched_pos >= RVC_PATTERN_LEN) continue;\n");
        e.append("        int next_pos = c->matched_pos;\n");
        e.append("        int next_event = mon->pattern_events[next_pos];\n");
        e.append("        if (next_event != event_type) continue;\n");
        e.append("        if (next_pos > 0 && c->matched_addrs[0] != addr) continue;\n");
        e.append("        if (next_pos > 0) {\n");
        e.append("            RVC_VectorClock* prev_vc = &c->matched_vcs[next_pos - 1];\n");
        e.append("            if (rvc_vc_happens_before(&event_vc, prev_vc))\n");
        e.append("                continue;\n");
        e.append("        }\n");
        e.append("        int should_create_new = (next_pos > 0);\n");
        e.append("        if (should_create_new && mon->candidate_count >= RVC_MAX_CANDIDATES)\n");
        e.append("            continue;\n");
        e.append("        RVC_Candidate* target;\n");
        e.append("        if (should_create_new) {\n");
        e.append("            target = &mon->candidates[mon->candidate_count];\n");
        e.append("            *target = *c;\n");
        e.append("            mon->candidate_count++;\n");
        e.append("        } else {\n");
        e.append("            target = c;\n");
        e.append("        }\n");
        e.append("        rvc_vc_copy(&target->matched_vcs[next_pos], &event_vc);\n");
        e.append("        target->matched_addrs[next_pos] = addr;\n");
        e.append("        target->matched_types[next_pos] = event_type;\n");
        e.append("        target->matched_locs[next_pos] = loc;\n");
        e.append("        target->matched_pos++;\n");
        e.append("        if (target->matched_pos >= RVC_PATTERN_LEN) {\n");
        e.append("            mon->violation_detected = 1;\n");
        e.append("            __rvc_pattern_report();\n");
        e.append("        }\n");
        e.append("    }\n");
        e.append("    if (mon->pattern_events[0] == event_type) {\n");
        e.append("        if (mon->candidate_count < RVC_MAX_CANDIDATES) {\n");
        e.append("            RVC_Candidate* c = &mon->candidates[mon->candidate_count++];\n");
        e.append("            c->matched_pos = 0;\n");
        e.append("            rvc_vc_copy(&c->matched_vcs[0], &event_vc);\n");
        e.append("            c->matched_addrs[0] = addr;\n");
        e.append("            c->matched_types[0] = event_type;\n");
        e.append("            c->matched_locs[0] = loc;\n");
        e.append("            c->matched_pos = 1;\n");
        e.append("            if (c->matched_pos >= RVC_PATTERN_LEN) {\n");
        e.append("                mon->violation_detected = 1;\n");
        e.append("                __rvc_pattern_report();\n");
        e.append("            }\n");
        e.append("        }\n");
        e.append("    }\n\n");
        // Event logging for backward matching
        e.append("    if (mon->event_log_count < RVC_MAX_EVENTS) {\n");
        e.append("        RVC_EventLogEntry* entry = &mon->event_log[mon->event_log_count];\n");
        e.append("        entry->event_type = event_type;\n");
        e.append("        entry->addr = addr;\n");
        e.append("        rvc_vc_copy(&entry->vc, &event_vc);\n");
        e.append("        entry->loc = loc;\n");
        e.append("        mon->event_log_count++;\n");
        e.append("    }\n\n");
        // Backward check
        e.append("    __rvc_backward_check(mon, event_type, addr, loc, &event_vc);\n");
        e.append("}\n\n");

        // Report function (iterates candidates, not thread states)
        // Also invokes the @match handler from the .mop file
        // (processedMatchAction already computed above)

        e.append("void __rvc_pattern_report(void) {\n");
        e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
        e.append("    for (int ci = 0; ci < mon->candidate_count; ci++) {\n");
        e.append("        RVC_Candidate* c = &mon->candidates[ci];\n");
        e.append("        if (c->matched_pos >= RVC_PATTERN_LEN) {\n");
        // Print each matched event's source location
//         e.append("            printf(\"Pattern matched events:\\n\");\n");
//         for (int pi = 0; pi < patternEvents.size(); pi++) {
//             e.append("            printf(\"  " + patternEvents.get(pi)
//                     + " at loc=%s\\n\", c->matched_locs[" + pi + "]);\n");
//         }
        e.append("            char* loc = c->matched_locs[RVC_PATTERN_LEN - 1];\n");
        e.append("            (void)loc;\n");
        // Insert the @match handler code
        if (processedMatchAction.trim().length() > 0) {
            // Indent each line of the handler action
            for (String line : processedMatchAction.split("\n")) {
                e.append("            " + line + "\n");
            }
        }
        e.append("        }\n");
        e.append("    }\n");
        e.append("}\n\n");

        // Per-event wrapper functions (all include pthread_t tid as first param)
        for (String eventName : allEvents) {
            String constEventName = rvcPrefix + specName + eventName;

            // wait has a special signature: (pthread_t tid, void* condvar, void* mutex, char* loc)
            if (eventName.equals("wait")) {
                e.append("void\n");
                e.append(constEventName + "(pthread_t tid, void* addr, void* mutex_addr, char* loc)\n");
                e.append("{\n");
//                 e.append("    printf(\"[WAIT] tid=%lu, condvar=%p, mutex=%p, loc=%s\\n\", (unsigned long)tid, addr, mutex_addr, loc);\n");
                if (cSpec != null && cSpec.getEvents().containsKey(eventName)) {
                    String action = cSpec.getEvents().get(eventName).getAction();
                    if (action != null && action.trim().length() > 0) {
                        e.append("    " + action + "\n");
                    }
                }
//                 e.append("    __RVC_DL_wait(tid, addr, mutex_addr , loc);\n");
                // Pass condvar as addr, mutex as extra info for HB tracking
                e.append("    __rvc_pattern_wait_event(RVC_EVENT_" + eventName.toUpperCase() + ", addr, mutex_addr, loc);\n");
                e.append("}\n\n");
                continue;
            }

            e.append("void\n");
            e.append(constEventName + "(pthread_t tid, void* addr, char* loc)\n");
            e.append("{\n");
            // Thread events: observation-only, just print
            if (eventName.equals("thread_create")) {
                e.append("    // Establish HB edge: parent -> child (POPL24)\n");
                e.append("    if (!__rvc_pattern_initialized) __rvc_pattern_init();\n");
                e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
                e.append("    pthread_t parent_tid = pthread_self();\n");
                e.append("    int parent_idx = __rvc_pattern_get_thread_index(parent_tid);\n");
                e.append("    if (parent_idx >= 0 && mon->created_count < RVC_MAX_THREADS) {\n");
                e.append("        rvc_vc_increment(&mon->thread_vcs[parent_idx], parent_idx);\n");
                e.append("        pthread_t child_tid = (pthread_t)(unsigned long)addr;\n");
                e.append("        mon->created_thread_ids[mon->created_count] = child_tid;\n");
                e.append("        rvc_vc_copy(&mon->created_thread_vcs[mon->created_count], &mon->thread_vcs[parent_idx]);\n");
                e.append("        mon->created_count++;\n");
                e.append("    }\n");
                e.append("    __RVC_SPD_create(tid, addr);\n");
                e.append("    __RVC_RaceHB_create(tid, addr);\n");
                e.append("    (void)tid;\n");
                e.append("}\n\n");
                continue;
            }
            if (eventName.equals("thread_join")) {
                e.append("    // Establish HB edge: child -> parent (POPL24)\n");
                e.append("    if (!__rvc_pattern_initialized) __rvc_pattern_init();\n");
                e.append("    RVC_PatternMonitor* mon = &__rvc_pattern_monitor;\n");
                e.append("    pthread_t parent_tid = pthread_self();\n");
                e.append("    int parent_idx = __rvc_pattern_get_thread_index(parent_tid);\n");
                e.append("    pthread_t child_tid = (pthread_t)(unsigned long)addr;\n");
                e.append("    int child_idx = __rvc_pattern_get_thread_index(child_tid);\n");
                e.append("    if (parent_idx >= 0 && child_idx >= 0) {\n");
                e.append("        rvc_vc_merge(&mon->thread_vcs[parent_idx], &mon->thread_vcs[child_idx]);\n");
                e.append("        rvc_vc_increment(&mon->thread_vcs[parent_idx], parent_idx);\n");
                e.append("    }\n");
                e.append("    __RVC_SPD_join(tid, addr);\n");
                e.append("    __RVC_RaceHB_join(tid, addr);\n");
                e.append("    (void)tid;\n");
                e.append("}\n\n");
                continue;
            }
            // Print event info for sync operations
            if (eventName.equals("signal") || eventName.equals("wait")
                    || eventName.equals("lock") || eventName.equals("unlock")) {
//                 e.append("    printf(\"[" + eventName.toUpperCase()
//                         + "] tid=%lu, addr=%p, loc=%s\\n\", (unsigned long)tid, addr, loc);\n");
            }

            //deadlock and RaceHB event runtimeverification
            //"lock", "unlock", "read", "write", "signal", "wait", "thread_create", "thread_join"
            switch (eventName) {
                case "lock":
                    e.append("    __RVC_SPD_lock(tid, addr, loc);\n");
                    //cmh change --
                    // e.append("    __RVC_RaceHB_lock(tid, addr);\n");
                    break;
                case "unlock":
                    e.append("    __RVC_SPD_unlock(tid, addr, loc);\n");
                    e.append("    __RVC_RaceHB_unlock(tid, addr);\n");
                    break;
                case "signal":
//                     e.append("    __RVC_DL_signal(tid, addr , loc);\n");
                    break;
                case "wait":
//                     e.append("    __RVC_DL_wait(tid, addr, mutex_addr , loc);\n");
                    break;
                case "read":
                    e.append("    __RVC_SPD_read(tid, addr, loc);\n");
                    e.append("    __RVC_RaceHB_read(tid, addr, loc);\n");
                    break;
                case "write":
                    e.append("    __RVC_SPD_write(tid, addr, loc);\n");
                    e.append("    __RVC_RaceHB_write(tid, addr, loc);\n");
                    break;
                case "atomic_rmw":
                    // Atomic RMW: acquire+release HB only, no race check, no SPD.
                    e.append("    __RVC_RaceHB_atomic_rmw(tid, addr, loc);\n");
                    break;
                case "atomic_lock":
                    // __sync spinlock primitives: lock-like modeling (H+P propagation).
                    e.append("    __RVC_RaceHB_atomic_lock(tid, addr, loc);\n");
                    break;
                case "thread_create":
                    e.append("    __RVC_SPD_create(tid, addr);\n");
                    e.append("    __RVC_RaceHB_create(tid, addr);\n");
                    break;
                case "thread_join":
                    e.append("    __RVC_SPD_join(tid, addr);\n");
                    e.append("    __RVC_RaceHB_join(tid, addr);\n");
                    break;
                default:
                    // 如果需要处理其他情况，可以在这里添加
                    break;
            }

            if (cSpec != null && cSpec.getEvents().containsKey(eventName)) {
                String action = cSpec.getEvents().get(eventName).getAction();
                if (action != null && action.trim().length() > 0) {
                    e.append("    " + action + "\n");
                }
            }
            e.append("    __rvc_pattern_event(RVC_EVENT_" + eventName.toUpperCase() + ", addr, loc);\n");
            e.append("}\n\n");
        }


        // `acquire` callback stub (see header declarations). Same args as the
        // lock event; invoked by instrumentation immediately after a successful
        // lock acquisition. Replace the printf with the real implementation.
        e.append("void " + rvcPrefix + specName + "acquire(pthread_t tid, void* addr, char* loc) {\n");
//         e.append("    printf(\"[ACQUIRE] tid=%lu, addr=%p, loc=%s\\n\", (unsigned long)tid, addr, loc);\n");
        e.append("    __RVC_RaceHB_lock(tid, addr);\n");
        e.append("}\n\n");

        // `mem_alloc` callback (custom signature (tid, base, size)): invoked by
        // instrumentation right after a malloc/calloc/realloc assignment.
        e.append("void " + rvcPrefix + specName + "mem_alloc(pthread_t tid, void* base, unsigned long size) {\n");
        e.append("    __RVC_RaceHB_mem_alloc(tid, base, size);\n");
        e.append("}\n\n");

        result.setProperty("event functions", e.toString());
        result.setProperty("monitoring body", "");
        result.setProperty("categories", "int " + rvcPrefix + specName + "violation = 0;\n");
        result.setProperty("reset", "void\n" + rvcPrefix + specName + "reset(void)\n{\n  __rvc_pattern_init();\n}\n");
        result.setProperty("config", "{}");

        return result;
    }

    @Override
    public LogicPluginShellResult process(LogicRepositoryType logicOutputXML,
                                          String events, boolean isSync, boolean isAfl) throws RVMException, IOException {
        if (logicOutputXML.getProperty().getLogic().toLowerCase()
                .compareTo(monitorType.toLowerCase()) != 0)
            throw new RVMException("Wrong type of monitor is given to Pattern Monitor.");
        allEvents = getEvents(events);
        LogicPluginShellResult logicShellResult = new LogicPluginShellResult();
        logicShellResult.startEvents = getEvents(logicOutputXML.getCreationEvents());
        logicShellResult.properties = getMonitorCode(logicOutputXML, isSync, isAfl);
        logicShellResult.properties = addEnableSets(
                logicShellResult.properties, logicOutputXML);
        return logicShellResult;
    }
}
