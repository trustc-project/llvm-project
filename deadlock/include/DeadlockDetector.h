#ifndef DEADLOCK_DEADLOCK_DETECTOR_H
#define DEADLOCK_DEADLOCK_DETECTOR_H

#include "LockGraph.h"
#include "LocksetAnalysis.h"
#include "ThreadAnalysis.h"
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace deadlock {

enum class DeadlockKind {
  Must,
  May
};

// Peahen-style: cycle classification
enum class CycleType {
  SingleThread,   // Single-threaded cycle (self-reacquire)
  MultiThread,    // Multi-threaded cycle (different threads)
  Concurrent,     // Multi-threaded and concurrent
  GateLocked,     // Protected by common gate lock (not concurrent)
  PathInfeasible, // Path conditions are contradictory
  Unknown
};

// Deadlock pattern classification for detailed reporting
enum class DeadlockType {
  ABBA,               // Classic two-lock AB-BA deadlock (most common)
  MultiThreadCycle,   // Multi-thread cycle with 3+ locks
  SelfDeadlock,       // Single-thread self-reacquire of non-reentrant lock
  NestedLockCycle,    // Nested locking with inconsistent order
  ConditionVariable,  // Condition variable misuse causing deadlock
  LockOrderViolation, // Inconsistent lock acquisition order
  Unknown
};

// Severity levels for prioritizing deadlock reports
enum class Severity {
  Critical, // Must deadlock, guaranteed to occur
  High,     // May deadlock, likely to occur under common scheduling
  Medium,   // Potential deadlock, requires specific timing
  Low       // Theoretical deadlock, very unlikely
};

struct DeadlockCycle {
  DeadlockKind Kind;
  std::vector<LockEdge> Cycle;
  std::string Description;

  // Peahen-style: cycle type and refinement info
  CycleType Type = CycleType::Unknown;
  bool IsRefined = false;       // Whether lazy refinement was applied
  std::string RefineReason;     // Reason for filtering (if filtered out)
  std::set<unsigned> ThreadIDs; // Thread IDs involved in the cycle

  // Enhanced reporting fields
  DeadlockType DeadlockPattern = DeadlockType::Unknown;
  Severity SeverityLevel = Severity::High;
  std::string ThreadInfo;      // Human-readable thread info
  std::string ResourceInfo;     // Resource competition details
  std::string CodeLocation;     // Primary code location (file:function:line)

  std::string toString() const;
  std::string toJson() const;
};

// Convert enum values to strings
inline std::string deadlockTypeToString(DeadlockType T) {
  switch (T) {
    case DeadlockType::ABBA: return "AB-BA Deadlock";
    case DeadlockType::MultiThreadCycle: return "Multi-Thread Cycle";
    case DeadlockType::SelfDeadlock: return "Self-Deadlock";
    case DeadlockType::NestedLockCycle: return "Nested Lock Cycle";
    case DeadlockType::ConditionVariable: return "Condition Variable Deadlock";
    case DeadlockType::LockOrderViolation: return "Lock Order Violation";
    default: return "Unknown";
  }
}

inline std::string severityToString(Severity S) {
  switch (S) {
    case Severity::Critical: return "Critical";
    case Severity::High: return "High";
    case Severity::Medium: return "Medium";
    case Severity::Low: return "Low";
    default: return "Unknown";
  }
}

inline std::string cycleTypeToString(CycleType T) {
  switch (T) {
    case CycleType::SingleThread: return "SingleThread";
    case CycleType::MultiThread: return "MultiThread";
    case CycleType::Concurrent: return "Concurrent";
    case CycleType::GateLocked: return "GateLocked";
    case CycleType::PathInfeasible: return "PathInfeasible";
    default: return "Unknown";
  }
}

// Optimization: hash for a normalized cycle (vector of LockInfo) so that
// cycle de-duplication is O(1) average instead of the previous O(C) linear
// scan over all known cycles (which made overall dedup O(C^2)).
struct LockInfoVecHash {
  size_t operator()(const std::vector<LockInfo> &V) const {
    size_t H = 0x9e3779b97f4a7c15ULL;
    for (const auto &L : V) {
      size_t h1 = std::hash<const llvm::Value *>{}(L.Base);
      size_t h2 = std::hash<int64_t>{}(L.Offset);
      size_t lh = h1 ^ (h2 << 1);
      H ^= lh + 0x9e3779b97f4a7c15ULL + (H << 6) + (H >> 2);
    }
    return H;
  }
};

struct LockInfoVecEq {
  bool operator()(const std::vector<LockInfo> &A,
                  const std::vector<LockInfo> &B) const {
    if (A.size() != B.size()) return false;
    for (size_t i = 0; i < A.size(); ++i)
      if (!(A[i] == B[i])) return false;
    return true;
  }
};

using CycleHashSet =
    std::unordered_set<std::vector<LockInfo>, LockInfoVecHash, LockInfoVecEq>;

// Reachability map used for SCC-internal cycle-enumeration pruning.
// For each vertex U in an SCC, stores the set of vertices reachable from U
// via edges that stay within the SCC.
struct ReachableMapTag {
  using InnerSet = std::unordered_set<LockInfo, LockInfoHash>;
  using Map = std::unordered_map<LockInfo, InnerSet, LockInfoHash>;
};
using ReachableMap = ReachableMapTag::Map;

class ThreadAnalysis;

class DeadlockDetector {
public:
  explicit DeadlockDetector(const LockGraph &Graph);
  // Peahen-style: constructor with lockset analysis for gate-lock checking
  DeadlockDetector(const LockGraph &Graph, const LocksetAnalysis &LA);
  // Constructor with thread analysis for multi-instance detection
  DeadlockDetector(const LockGraph &Graph, const LocksetAnalysis &LA,
                   const ThreadAnalysis &TA);

  std::vector<DeadlockCycle> detect();

  void setDetectMustOnly(bool Val) { DetectMustOnly = Val; }
  void setMaxCycleLength(unsigned Val) { MaxCycleLength = Val; }
  void setMaxCyclesFound(unsigned Val) { MaxCyclesFound = Val; }
  void setVerbose(bool V) { Verbose = V; }

  // Peahen-style: enable/disable lazy refinements
  void setEnableGateLock(bool Val) { EnableGateLock = Val; }
  void setEnableThreadRefine(bool Val) { EnableThreadRefine = Val; }
  void setEnableNonConcurrent(bool Val) { EnableNonConcurrent = Val; }
  void setEnablePathFeasible(bool Val) { EnablePathFeasible = Val; }

  // Peahen-style: statistics
  unsigned getInitialCycleCount() const { return InitialCycleCount; }
  unsigned getAfterThreadRefineCount() const { return AfterThreadRefineCount; }
  unsigned getAfterGateLockCount() const { return AfterGateLockCount; }
  unsigned getAfterPathFeasibleCount() const { return AfterPathFeasibleCount; }

private:
  LockGraph Graph;
  const LocksetAnalysis *LocksetAna = nullptr;
  const ThreadAnalysis *ThreadAna = nullptr;

  bool DetectMustOnly = false;
  unsigned MaxCycleLength = 4;
  // Optimization: raised safety cap. The previous default of 50 combined with
  // the V>200 starting-point cutoff caused severe false negatives on large
  // lock graphs (e.g. only 26/129 cycles detected on the 128-pair stress
  // test). SCC pruning makes a higher cap affordable.
  unsigned MaxCyclesFound = 500;

  // Peahen-style: refinement control
  bool EnableGateLock = true;
  bool EnableThreadRefine = true;
  bool EnableNonConcurrent = true;
  bool EnablePathFeasible = true;
  bool Verbose = false;

  // Peahen-style: statistics
  unsigned InitialCycleCount = 0;
  unsigned AfterThreadRefineCount = 0;
  unsigned AfterGateLockCount = 0;
  unsigned AfterPathFeasibleCount = 0;

  std::vector<DeadlockCycle> findMustDeadlocks();
  std::vector<DeadlockCycle> findMayDeadlocks();

  // === Optimization: SCC-based cycle detection ===
  // Replaces the previous findCyclesDFS/dfsHelper. Tarjan's algorithm computes
  // strongly connected components in O(V+E). Elementary-cycle enumeration is
  // then performed *only within* non-trivial SCCs, pruning the acyclic
  // portion of the lock graph entirely. This removes the previous
  // V>200 starting-point cutoff (a source of false negatives) while keeping
  // the search bounded.
  std::vector<std::vector<LockInfo>> findCyclesSCC(
      const LockGraph &G, unsigned int MaxLen);

  // Tarjan SCC over the lock graph. Returns a list of SCCs; each SCC with
  // size > 1 (or a self-loop) is a candidate region for cycle enumeration.
  std::vector<std::vector<LockInfo>> computeSCCs(const LockGraph &G);

  // Enumerate elementary cycles within a single SCC via bounded DFS.
  void enumerateCyclesInSCC(
      const LockGraph &G,
      const std::vector<LockInfo> &SCC,
      unsigned int MaxLen,
      std::vector<std::vector<LockInfo>> &Cycles,
      CycleHashSet &Seen);

  void dfsCycle(const LockGraph &G,
                const LockInfo &Current,
                const LockInfo &Start,
                const std::unordered_set<LockInfo, LockInfoHash> &SCCSet,
                const ReachableMap &CanReach,
                std::vector<LockInfo> &Path,
                std::unordered_set<LockInfo, LockInfoHash> &OnPath,
                unsigned int MaxLen,
                std::vector<std::vector<LockInfo>> &Cycles,
                CycleHashSet &Seen);

  DeadlockCycle constructCycle(DeadlockKind Kind,
                               const std::vector<LockInfo> &CycleLocks);

  std::vector<LockInfo> normalizeCycle(
      const std::vector<LockInfo> &Cycle);

  // === Peahen-style: Three Lazy Refinements ===

  // Refinement 1: Single/Multi-threaded cycle computation (§4.2.1)
  std::vector<DeadlockCycle> refineThreadIdentification(
      std::vector<DeadlockCycle> &Cycles);

  // Refinement 2: Concurrent cycle computation (§4.2.2)
  std::vector<DeadlockCycle> refineGateLock(
      std::vector<DeadlockCycle> &Cycles);

  // Refinement 2b: Non-concurrency analysis (§4.2.2)
  std::vector<DeadlockCycle> refineNonConcurrent(
      std::vector<DeadlockCycle> &Cycles);

  // Refinement 3: Path-feasible cycle computation (§4.2.3)
  std::vector<DeadlockCycle> refinePathFeasible(
      std::vector<DeadlockCycle> &Cycles);

  // Helper: get thread IDs from a cycle's edges
  std::set<unsigned> getThreadIDsFromCycle(const DeadlockCycle &DC) const;

  // Helper: check if two lock acquisitions share a common gate lock
  bool hasCommonGateLock(const LockEdge &Edge1, const LockEdge &Edge2) const;

  // Helper: check if an instruction is reachable from another
  // considering fork/join synchronization
  bool canExecuteConcurrently(const llvm::Instruction *I1,
                               const llvm::Instruction *I2) const;

  // Helper: check path feasibility within a function.
  // Optimization: uses LLVM DominatorTree to detect mutually exclusive
  // branches beyond direct if-else successors, improving precision
  // (fewer false positives from infeasible paths).
  bool isPathFeasible(const llvm::Instruction *I1,
                      const llvm::Instruction *I2) const;

  // === Double-lock (self-deadlock) detection ===
  // Scans every function body for "acquire(X) while already holding X" along
  // any single-thread path. addEdge() explicitly rejects From==To edges and
  // removeSelfLoops() discards any self-edges, so regular SCC-based cycle
  // detection can never see self-deadlocks. This dedicated pass restores
  // coverage by querying the LocksetAnalysis's per-instruction held-set.
  std::vector<DeadlockCycle> detectDoubleLocks();

  // Convenience: build a 1-edge self-cycle (L -> L) used by detectDoubleLocks
  // and by any future self-edge reports. The resulting DeadlockCycle has
  // DeadlockType::SelfDeadlock / CycleType::SingleThread.
  DeadlockCycle makeSelfDeadlock(DeadlockKind Kind,
                                 const LockInfo &L,
                                 const llvm::Instruction *AcquireInst,
                                 const llvm::Function *Ctx);
};

} // namespace deadlock

#endif
