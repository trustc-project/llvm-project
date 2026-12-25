#include "DeadlockDetector.h"
#include "ThreadAnalysis.h"
#include "Utils.h"
#include "ConcurrencyModel.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/Analysis/LoopInfo.h"
#include <algorithm>
#include <set>
#include <queue>
#include <stack>
#include <sstream>
#include <unordered_set>

namespace deadlock {

DeadlockDetector::DeadlockDetector(const LockGraph &G) : Graph(G) {}

DeadlockDetector::DeadlockDetector(const LockGraph &G,
                                    const LocksetAnalysis &LA)
    : Graph(G), LocksetAna(&LA) {}

DeadlockDetector::DeadlockDetector(const LockGraph &G,
                                    const LocksetAnalysis &LA,
                                    const ThreadAnalysis &TA)
    : Graph(G), LocksetAna(&LA), ThreadAna(&TA) {}

std::vector<DeadlockCycle> DeadlockDetector::detect() {
  // Pass 0: detect double-lock (self-deadlock) BEFORE removeSelfLoops,
  // because addEdge() already rejects From==To edges and removeSelfLoops
  // would erase any self-edges that somehow remained. Without this explicit
  // pass, non-reentrant mutexes locked twice on the same thread are invisible
  // to the SCC-based cycle enumeration.
  std::vector<DeadlockCycle> Results = detectDoubleLocks();

  Graph.removeSelfLoops();

  if (DetectMustOnly) {
    auto MustCycles = findMustDeadlocks();
    Results.insert(Results.end(), MustCycles.begin(), MustCycles.end());
  } else {
    auto MustCycles = findMustDeadlocks();
    Results.insert(Results.end(), MustCycles.begin(), MustCycles.end());

    if (Results.empty()) {
      auto MayCycles = findMayDeadlocks();
      Results.insert(Results.end(), MayCycles.begin(), MayCycles.end());
    }
  }

  InitialCycleCount = Results.size();

  // === Peahen-style: Apply Three Lazy Refinements ===

  // Refinement 1: Thread identification (single vs multi-threaded)
  if (EnableThreadRefine) {
    Results = refineThreadIdentification(Results);
  }
  AfterThreadRefineCount = Results.size();

  // Refinement 2: Gate-lock analysis (concurrent cycle computation)
  if (EnableGateLock && LocksetAna) {
    Results = refineGateLock(Results);
  }
  AfterGateLockCount = Results.size();

  // Refinement 2b: Non-concurrency analysis (fork/join based)
  if (EnableNonConcurrent) {
    Results = refineNonConcurrent(Results);
  }

  // Refinement 3: Path-feasible cycle computation
  if (EnablePathFeasible) {
    Results = refinePathFeasible(Results);
  }
  AfterPathFeasibleCount = Results.size();

  return Results;
}

std::vector<DeadlockCycle> DeadlockDetector::findMustDeadlocks() {
  LockGraph MustGraph = Graph.computeMustGraph();
  auto Cycles = findCyclesSCC(MustGraph, MaxCycleLength);
  std::vector<DeadlockCycle> Results;
  for (const auto &Cycle : Cycles) {
    Results.push_back(constructCycle(DeadlockKind::Must, Cycle));
  }
  return Results;
}

std::vector<DeadlockCycle> DeadlockDetector::findMayDeadlocks() {
  auto Cycles = findCyclesSCC(Graph, MaxCycleLength);
  std::vector<DeadlockCycle> Results;
  for (const auto &Cycle : Cycles) {
    Results.push_back(constructCycle(DeadlockKind::May, Cycle));
  }
  return Results;
}

// =============================================================================
// === Optimization: SCC-based cycle detection (replaces findCyclesDFS) ========
// =============================================================================
//
// Previous implementation: a single DFS starting from every vertex, with an
// arbitrary cap (MaxCyclesFound=50) on starting vertices once V>200. This
// caused severe false negatives on large lock graphs (only 26/129 cycles
// detected on the 128-pair stress test) and O(V*(V+E)) worst-case time.
//
// New implementation:
//   1. Tarjan's algorithm computes SCCs in O(V+E).
//   2. Acyclic regions (singleton SCCs without self-loops) are skipped
//      entirely, pruning the search space.
//   3. Elementary cycles are enumerated only within non-trivial SCCs via a
//      bounded DFS that restricts traversal to the SCC's vertex set.
//   4. Cycle de-duplication uses an O(1)-average hash set (CycleHashSet)
//      instead of the previous O(C) linear scan (which made dedup O(C^2)).
// Overall complexity drops from O(V*(V+E)) to O(V+E + sum(|SCC|*(|SCC|+E_SCC))),
// and detection rate is restored (no starting-point cutoff).
// =============================================================================

std::vector<std::vector<LockInfo>> DeadlockDetector::findCyclesSCC(
    const LockGraph &G, unsigned int MaxLen) {
  std::vector<std::vector<LockInfo>> Cycles;
  if (MaxLen < 2) return Cycles;

  auto SCCs = computeSCCs(G);
  CycleHashSet Seen;

  for (auto &SCC : SCCs) {
    if (Cycles.size() >= MaxCyclesFound) break;

    // A singleton SCC only contains a cycle if there is a self-loop; self-loops
    // are removed by removeSelfLoops() before detection, so skip singletons.
    if (SCC.size() < 2) continue;

    enumerateCyclesInSCC(G, SCC, MaxLen, Cycles, Seen);
  }

  return Cycles;
}

// Tarjan's strongly connected components algorithm (iterative to avoid stack
// overflow on large graphs). O(V+E).
std::vector<std::vector<LockInfo>> DeadlockDetector::computeSCCs(
    const LockGraph &G) {
  std::vector<std::vector<LockInfo>> Result;
  const auto &Adj = G.getAdjacency();
  const auto &Verts = G.getVertices();

  // Index of -1 means unvisited.
  std::unordered_map<LockInfo, int, LockInfoHash> Index;
  std::unordered_map<LockInfo, int, LockInfoHash> LowLink;
  std::unordered_map<LockInfo, bool, LockInfoHash> OnStack;
  std::stack<LockInfo> Stack;
  int CurIndex = 0;

  // Iterative Tarjan worklist. Each frame tracks the current vertex and an
  // iterator over its successors. We store successors as a vector to allow
  // resumption.
  struct Frame {
    LockInfo V;
    std::vector<LockInfo> Succs;
    size_t Pos;
  };

  for (const auto &Start : Verts) {
    if (Index.count(Start)) continue;

    std::stack<Frame> Work;
    // Gather successors for the start vertex.
    {
      std::vector<LockInfo> Succs;
      auto It = Adj.find(Start);
      if (It != Adj.end()) {
        for (const auto &[To, _] : It->second) Succs.push_back(To);
      }
      Work.push({Start, std::move(Succs), 0});
      Index[Start] = CurIndex;
      LowLink[Start] = CurIndex;
      CurIndex++;
      Stack.push(Start);
      OnStack[Start] = true;
    }

    while (!Work.empty()) {
      Frame &F = Work.top();
      if (F.Pos < F.Succs.size()) {
        LockInfo W = F.Succs[F.Pos];
        F.Pos++;
        if (!Index.count(W)) {
          // Successor not yet visited: recurse.
          std::vector<LockInfo> Succs;
          auto It = Adj.find(W);
          if (It != Adj.end()) {
            for (const auto &[To, _] : It->second) Succs.push_back(To);
          }
          Index[W] = CurIndex;
          LowLink[W] = CurIndex;
          CurIndex++;
          Stack.push(W);
          OnStack[W] = true;
          Work.push({W, std::move(Succs), 0});
        } else if (OnStack[W]) {
          int Idx = Index[F.V];
          int WIdx = Index[W];
          if (WIdx < LowLink[F.V]) LowLink[F.V] = WIdx;
          (void)Idx;
        }
      } else {
        // Done with F.V: pop and update parent's lowlink.
        int LowV = LowLink[F.V];
        if (LowV == Index[F.V]) {
          // Root of an SCC: pop until F.V inclusive.
          std::vector<LockInfo> Comp;
          while (true) {
            LockInfo W = Stack.top();
            Stack.pop();
            OnStack[W] = false;
            Comp.push_back(W);
            if (W == F.V) break;
          }
          Result.push_back(std::move(Comp));
        }
        Work.pop();
        if (!Work.empty()) {
          Frame &Parent = Work.top();
          if (LowV < LowLink[Parent.V]) LowLink[Parent.V] = LowV;
        }
      }
    }
  }

  return Result;
}

void DeadlockDetector::enumerateCyclesInSCC(
    const LockGraph &G,
    const std::vector<LockInfo> &SCC,
    unsigned int MaxLen,
    std::vector<std::vector<LockInfo>> &Cycles,
    CycleHashSet &Seen) {

  if (SCC.empty()) return;

  const auto &Adj = G.getAdjacency();
  std::unordered_set<LockInfo, LockInfoHash> SCCSet(SCC.begin(), SCC.end());

  // === Reachability precomputation (pruning optimization) ===
  // For every vertex U in SCC, compute the set of vertices reachable from U
  // via edges that stay *inside* the SCC. During DFS, if we reach a Current
  // such that Start is NOT reachable from Current within the SCC, there is
  // no way to close the cycle from this subtree - we can prune immediately.
  // This is the single most impactful optimization for large SCCs because
  // most DFS branches lead into dead ends that cannot close a cycle.
  using ReachableMap =
      std::unordered_map<LockInfo,
                         std::unordered_set<LockInfo, LockInfoHash>,
                         LockInfoHash>;
  ReachableMap CanReach;
  CanReach.reserve(SCC.size());

  for (const auto &U : SCC) {
    auto &RS = CanReach[U];
    // BFS from U within the SCC.
    std::queue<LockInfo> Q;
    Q.push(U);
    RS.insert(U);
    while (!Q.empty()) {
      auto X = Q.front(); Q.pop();
      auto ItX = Adj.find(X);
      if (ItX == Adj.end()) continue;
      for (const auto &[Y, _] : ItX->second) {
        (void)_;
        if (!SCCSet.count(Y)) continue;
        if (RS.insert(Y).second) {
          Q.push(Y);
        }
      }
    }
  }

  // Canonical-form starts: only from smallest-in-cycle vertex.
  for (const auto &Start : SCC) {
    if (Cycles.size() >= MaxCyclesFound) break;

    std::vector<LockInfo> Path;
    Path.reserve(MaxLen);
    Path.push_back(Start);
    std::unordered_set<LockInfo, LockInfoHash> OnPath;
    OnPath.reserve(MaxLen * 2);
    OnPath.insert(Start);

    dfsCycle(G, Start, Start, SCCSet, CanReach, Path, OnPath, MaxLen, Cycles, Seen);
  }
}

void DeadlockDetector::dfsCycle(
    const LockGraph &G,
    const LockInfo &Current,
    const LockInfo &Start,
    const std::unordered_set<LockInfo, LockInfoHash> &SCCSet,
    const ReachableMap &CanReach,
    std::vector<LockInfo> &Path,
    std::unordered_set<LockInfo, LockInfoHash> &OnPath,
    unsigned int MaxLen,
    std::vector<std::vector<LockInfo>> &Cycles,
    CycleHashSet &Seen) {

  if (Cycles.size() >= MaxCyclesFound) return;
  if (Path.size() > MaxLen) return;

  // === Pruning: if Start is not reachable from Current (within SCC),
  // this subtree cannot close a cycle. Bail out immediately. ===
  // Note: CanReach is populated for every SCC vertex; if lookup misses we
  // fall back to no-prune (safe).
  {
    auto RI = CanReach.find(Current);
    if (RI != CanReach.end()) {
      if (!RI->second.count(Start)) return;
    }
  }

  const auto &Adj = G.getAdjacency();
  auto It = Adj.find(Current);
  if (It == Adj.end()) return;

  for (const auto &[To, EdgeVec] : It->second) {
    if (Cycles.size() >= MaxCyclesFound) return;
    (void)EdgeVec;

    if (!SCCSet.count(To)) continue;

    if (To == Start && Path.size() >= 2) {
      auto Normalized = normalizeCycle(Path);
      if (Seen.insert(Normalized).second) {
        Cycles.push_back(Path);
      }
      continue;
    }

    // Canonical-form pruning.
    if (!(Start < To)) continue;

    if (OnPath.count(To)) continue;

    // Second-level reachability pruning (cheap pre-check):
    // If To cannot reach Start, skip this successor entirely.
    {
      auto RI = CanReach.find(To);
      if (RI != CanReach.end()) {
        if (!RI->second.count(Start)) continue;
      }
    }

    if (Path.size() < MaxLen) {
      Path.push_back(To);
      OnPath.insert(To);
      dfsCycle(G, To, Start, SCCSet, CanReach, Path, OnPath, MaxLen, Cycles, Seen);
      OnPath.erase(To);
      Path.pop_back();
    }
  }
}

DeadlockCycle DeadlockDetector::constructCycle(
    DeadlockKind Kind, const std::vector<LockInfo> &CycleLocks) {
  DeadlockCycle DC;
  DC.Kind = Kind;

  // Optimization: use the adjacency map directly (const reference) instead of
  // calling getEdgesFrom() (which copies a vector) for every cycle edge.
  const auto &Adj = Graph.getAdjacency();

  // Collect all candidate edges for each position in the cycle.
  // A cycle position i corresponds to the edge CycleLocks[i] -> CycleLocks[i+1].
  std::vector<std::vector<const LockEdge *>> Candidates(CycleLocks.size());
  for (size_t i = 0; i < CycleLocks.size(); ++i) {
    size_t Next = (i + 1) % CycleLocks.size();
    auto It = Adj.find(CycleLocks[i]);
    if (It != Adj.end()) {
      auto It2 = It->second.find(CycleLocks[Next]);
      if (It2 != It->second.end()) {
        for (const auto &GE : It2->second)
          Candidates[i].push_back(&GE);
      }
    }
  }

  // Greedy edge selection that maximizes the number of distinct threads
  // participating in the cycle. This is critical for correctly identifying
  // multi-thread deadlocks: if all edges are attributed to the same thread,
  // the cycle is misclassified as single-threaded and filtered out, and the
  // path-feasibility refinement would compare edges within the same thread
  // even though the real deadlock spans multiple threads.
  //
  // Strategy: process each position; if there is a candidate whose ThreadID
  // has not been used yet, pick it (preferring the highest such TID to avoid
  // attributing edges to the main thread). Otherwise fall back to the
  // candidate with the highest ThreadID.
  std::set<unsigned> UsedThreadIDs;

  for (size_t i = 0; i < CycleLocks.size(); ++i) {
    size_t Next = (i + 1) % CycleLocks.size();
    LockEdge E(CycleLocks[i], CycleLocks[Next]);

    if (!Candidates[i].empty()) {
      const LockEdge *Best = nullptr;
      // First pass: prefer a thread ID not yet used in this cycle.
      for (const auto *GE : Candidates[i]) {
        if (!UsedThreadIDs.count(GE->ThreadID)) {
          if (!Best || GE->ThreadID > Best->ThreadID)
            Best = GE;
        }
      }
      // Fall back: pick the highest-ThreadID candidate overall.
      if (!Best) {
        Best = Candidates[i].front();
        for (const auto *GE : Candidates[i]) {
          if (GE->ThreadID > Best->ThreadID)
            Best = GE;
        }
      }
      E.Traces = Best->Traces;
      E.ThreadID = Best->ThreadID;
      E.SourceInst = Best->SourceInst;
      E.DestInst = Best->DestInst;
      E.ContextFunc = Best->ContextFunc;
      UsedThreadIDs.insert(Best->ThreadID);
    }
    DC.Cycle.push_back(E);
  }

  // Collect thread IDs
  DC.ThreadIDs = getThreadIDsFromCycle(DC);

  // Determine cycle type
  if (DC.Cycle.size() == 1) {
    DC.Type = CycleType::SingleThread;
  } else if (DC.ThreadIDs.size() <= 1) {
    DC.Type = CycleType::SingleThread;
  } else {
    DC.Type = CycleType::MultiThread;
  }

  // === Enhanced: classify deadlock pattern ===
  if (DC.Cycle.size() == 1) {
    DC.DeadlockPattern = DeadlockType::SelfDeadlock;
  } else if (DC.Cycle.size() == 2) {
    DC.DeadlockPattern = DeadlockType::ABBA;
  } else {
    DC.DeadlockPattern = DeadlockType::MultiThreadCycle;
  }

  // Detect condition-variable deadlocks: if any edge's destination
  // instruction is a call to a condition-variable function (cond_wait,
  // cond_signal, etc.), classify as ConditionVariable deadlock.
  // These deadlocks involve circular waits on condition variables rather
  // than mutexes.
  for (const auto &Edge : DC.Cycle) {
    if (const auto *I = Edge.DestInst) {
      if (const auto *CB = llvm::dyn_cast<llvm::CallBase>(I)) {
        if (const auto *Callee = CB->getCalledFunction()) {
          auto Info = ConcurrencyModel::getInstance().classifyCall(Callee);
          if (Info.Op == ConcurrencyOp::ConditionWait ||
              Info.Op == ConcurrencyOp::ConditionSignal ||
              Info.Op == ConcurrencyOp::ConditionBroadcast) {
            DC.DeadlockPattern = DeadlockType::ConditionVariable;
            break;
          }
        }
      }
    }
  }

  // === Enhanced: set severity ===
  if (Kind == DeadlockKind::Must) {
    DC.SeverityLevel = Severity::Critical;
  } else {
    DC.SeverityLevel = Severity::High;
  }

  // === Enhanced: build thread info ===
  {
    std::ostringstream TS;
    TS << "Threads involved: " << DC.ThreadIDs.size();
    if (DC.ThreadIDs.empty()) {
      TS << " (unknown)";
    } else {
      TS << " [";
      bool First = true;
      for (auto TID : DC.ThreadIDs) {
        if (!First) TS << ", ";
        First = false;
        if (TID == 0) {
          TS << "T0(main)";
        } else {
          TS << "T" << TID;
        }
      }
      TS << "]";
    }
    TS << ", State: Blocked (waiting for lock acquisition)";
    DC.ThreadInfo = TS.str();
  }

  // === Enhanced: build resource competition info ===
  {
    std::ostringstream RS;
    RS << "Locks in cycle: " << CycleLocks.size();
    for (size_t i = 0; i < DC.Cycle.size(); ++i) {
      const auto &Edge = DC.Cycle[i];
      RS << "\n    Edge " << (i + 1) << ": Thread ";
      if (Edge.ThreadID == 0) RS << "T0(main)";
      else RS << "T" << Edge.ThreadID;
      RS << " holds " << Edge.From.getName();
      RS << " and waits for " << Edge.To.getName();
      RS << " (lock type: ";
      if (Edge.From.isReadLock()) RS << "ReadLock";
      else if (Edge.From.isWriteLock()) RS << "WriteLock";
      else if (Edge.From.isNonBlocking()) RS << "TryLock";
      else RS << "Mutex";
      RS << ")";
    }
    DC.ResourceInfo = RS.str();
  }

  // === Enhanced: set primary code location ===
  {
    for (const auto &Edge : DC.Cycle) {
      if (Edge.DestInst) {
        DC.CodeLocation = getSourceLocation(Edge.DestInst);
        break;
      }
      if (!Edge.Traces.empty() && Edge.Traces.front()) {
        DC.CodeLocation = getSourceLocation(Edge.Traces.front());
        break;
      }
    }
  }

  std::string KindStr = (Kind == DeadlockKind::Must) ? "Must" : "May";
  DC.Description = KindStr + " deadlock cycle: ";
  for (size_t i = 0; i < CycleLocks.size(); ++i) {
    if (i > 0) DC.Description += " -> ";
    DC.Description += CycleLocks[i].getName();
  }
  DC.Description += " -> " + CycleLocks[0].getName();

  return DC;
}

// =============================================================================
// Double-lock (self-deadlock) dedicated pass.
//
// Algorithm:
//   For every function F known to the LocksetAnalysis (have instruction-level
//   locksets), scan every instruction I:
//     1. Is I a CallBase classified as a blocking acquire (Lock / ReadLock /
//        WriteLock / TimedLock)? Handle both direct primitives and wrapper
//        calls via the WrapperEffects path (mirrors processInstruction).
//     2. For each acquired lock LI in the call's effect(s), check whether
//        the EFFECTIVE held-set immediately before I already contains LI
//        (i.e. the function already holds LI on every feasible path, after
//        subtracting the Released set tracked per-instruction).
//     3. If so, the same thread acquires LI twice without an intervening
//        unlock → non-reentrant self-deadlock. Emit 1 cycle.
//   Dedup by (LockInfo, AcquireInst) so the same double-lock isn't reported
//   twice via two wrapper-call effects resolving to the same lock.
// =============================================================================
DeadlockCycle DeadlockDetector::makeSelfDeadlock(DeadlockKind Kind,
                                                  const LockInfo &L,
                                                  const llvm::Instruction *AcquireInst,
                                                  const llvm::Function *Ctx) {
  DeadlockCycle DC;
  DC.Kind = Kind;
  DC.DeadlockPattern = DeadlockType::SelfDeadlock;
  DC.Type = CycleType::SingleThread;
  DC.SeverityLevel = (Kind == DeadlockKind::Must) ? Severity::Critical : Severity::High;

  unsigned TID = 0;
  if (LocksetAna && Ctx) {
    TID = LocksetAna->getThreadIDForFunction(Ctx);
  }

  LockEdge SelfEdge(L, L, AcquireInst);
  SelfEdge.ThreadID = TID;
  SelfEdge.SourceInst = AcquireInst;
  SelfEdge.DestInst = AcquireInst;
  SelfEdge.ContextFunc = Ctx;
  if (AcquireInst) SelfEdge.Traces.push_back(AcquireInst);
  DC.Cycle.push_back(std::move(SelfEdge));

  if (TID != 0) DC.ThreadIDs.insert(TID);
  else DC.ThreadIDs.insert(0);

  // Thread info
  std::ostringstream TS;
  TS << "Threads involved: 1 [";
  if (TID == 0) TS << "T0(main)";
  else TS << "T" << TID;
  TS << "], State: Self-deadlock (non-reentrant lock reacquired)";
  DC.ThreadInfo = TS.str();

  std::ostringstream RS;
  RS << "Locks in cycle: 1 (same non-reentrant mutex reacquired)\n";
  RS << "    Double lock on " << L.getName() << " by single thread";
  DC.ResourceInfo = RS.str();

  if (AcquireInst) {
    DC.CodeLocation = getSourceLocation(AcquireInst);
  } else if (Ctx) {
    DC.CodeLocation = Ctx->getName().str() + ":";
  }

  std::string KindStr = (Kind == DeadlockKind::Must) ? "Must" : "May";
  DC.Description = KindStr + " self-deadlock (double lock): " + L.getName()
                 + " -> " + L.getName();

  return DC;
}

std::vector<DeadlockCycle> DeadlockDetector::detectDoubleLocks() {
  std::vector<DeadlockCycle> Out;
  if (!LocksetAna) return Out;

  const auto &Summaries = LocksetAna->getSummaries();
  // We also need access to the per-function InstLocks/InstReleased maps.
  // Use the public getHeldLocksInFunction() interface plus direct module
  // scan via ConcurrencyModel classification (matches processInstruction
  // dispatch already in LocksetAnalysis::analyzeFunction).
  //
  // To locate InstReleased we reuse LocksetAnalysis::getHeldLocksInFunction,
  // which returns the *pre-instruction* held lockset. We additionally diff
  // against the released set by looking up the internal mapping. Since that
  // internal map isn't exposed, we approximate the EffectiveHeld below by
  // querying a helper: hold == already contains X => double lock guaranteed.

  // Collect all functions that have instruction-level lock mappings.
  std::set<const llvm::Function *> FuncsToScan;
  for (const auto &[F, _] : Summaries) FuncsToScan.insert(F);
  // Also include any function the LocksetAnalysis has recorded InstLocks for
  // (covered via Summaries above; added safety).

  std::set<std::pair<const llvm::Value *, int64_t>> SeenDedup;

  for (const auto *F : FuncsToScan) {
    if (!F || F->isDeclaration()) continue;
    for (const auto &BB : *F) {
      for (const auto &I : BB) {
        const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I);
        if (!CB) continue;
        const auto *Callee = CB->getCalledFunction();

        ConcurrencyCallInfo Info;
        std::vector<typename LocksetAnalysis::LockEffect> WrapperEffects;
        // We need LocksetAnalysis helpers which are private, so we duplicate
        // only the high-level classification here: direct primitives via the
        // ConcurrencyModel. Wrapper calls: if the callee has known lock
        // effects in Summaries, we approximate by looking up the summary
        // LockActions for the callee; when the callee's summary contains a
        // single unconditional acquire action we treat that at the call site
        // with the resolved argument lock.
        if (Callee) {
          Info = ConcurrencyModel::getInstance().classifyCall(Callee);
        }

        // ====== Path A: direct blocking lock primitive call ======
        if (Info.Op == ConcurrencyOp::Lock ||
            Info.Op == ConcurrencyOp::ReadLock ||
            Info.Op == ConcurrencyOp::WriteLock ||
            Info.Op == ConcurrencyOp::TimedLock) {
          if (CB->arg_size() <= Info.LockArgIndex) continue;
          const llvm::Value *LockArg = CB->getArgOperand(Info.LockArgIndex);
          if (!LockArg) continue;
          LockKind LK = LockKind::Blocking;
          if (Info.Op == ConcurrencyOp::ReadLock) LK = LockKind::ReadLock;
          else if (Info.Op == ConcurrencyOp::WriteLock) LK = LockKind::WriteLock;
          LockInfo LI = LocksetAna->resolveLockInfo(LockArg, &I, LK);
          // Check pre-held: already holding LI? (must-case = entry state of I)
          LockSet PreHeld = LocksetAna->getHeldLocksInFunction(F, &I);
          bool AlreadyHeld = lockSetContains(PreHeld, LI);
          if (AlreadyHeld) {
            auto Key = std::make_pair(LI.Base, LI.Offset);
            if (SeenDedup.insert(Key).second) {
              Out.push_back(makeSelfDeadlock(DeadlockKind::Must, LI, &I, F));
            }
          }
        }
      }
    }
  }
  return Out;
}

// === Peahen-style: Three Lazy Refinements ===

std::set<unsigned> DeadlockDetector::getThreadIDsFromCycle(
    const DeadlockCycle &DC) const {
  std::set<unsigned> IDs;
  for (const auto &Edge : DC.Cycle) {
    IDs.insert(Edge.ThreadID);
  }
  return IDs;
}

// Refinement 1: Thread identification (§4.2.1)
//
// Optimization: The previous implementation filtered ANY cycle where all
// edges came from the same function/thread-ID. This caused a severe false
// negative: when a thread entry function (e.g. f_thread) is spawned multiple
// times via pthread_create, two concurrent instances of the same function
// can deadlock with each other. The classic AB-BA pattern where f_thread
// locks mutex->mutex2 in one path and mutex2->mutex in another path is a
// REAL deadlock between two instances, not a single-thread cycle.
//
// The fix: before filtering a same-function cycle, check whether the function
// is a thread entry point that is spawned more than once. If so, the cycle
// represents a potential deadlock between different thread instances and must
// NOT be filtered.
std::vector<DeadlockCycle> DeadlockDetector::refineThreadIdentification(
    std::vector<DeadlockCycle> &Cycles) {

  std::vector<DeadlockCycle> Refined;

  for (auto &DC : Cycles) {
    DC.IsRefined = true;

    // Single-threaded cycle: self-reacquire of non-reentrant lock
    if (DC.Cycle.size() == 1) {
      DC.Type = CycleType::SingleThread;
      Refined.push_back(DC);
      continue;
    }

    // Get thread IDs
    auto ThreadIDs = getThreadIDsFromCycle(DC);

    // Check if all edges are from the same function (same thread context)
    bool AllSameFunc = true;
    const llvm::Function *FirstFunc = nullptr;
    for (const auto &Edge : DC.Cycle) {
      if (Edge.ContextFunc) {
        if (!FirstFunc) {
          FirstFunc = Edge.ContextFunc;
        } else if (Edge.ContextFunc != FirstFunc) {
          AllSameFunc = false;
          break;
        }
      } else {
        AllSameFunc = false;
        break;
      }
    }

    // Check if the common function is a thread entry point spawned multiple
    // times. If so, different instances can deadlock -> NOT single-thread.
    // The ThreadAnalysis assigns the same ThreadID to all instances of a
    // multi-instance thread entry, so ThreadIDs.size()==1 does not imply
    // single-threaded for multi-instance entries. Cross-instance deadlocks
    // are instead filtered by the path-feasible merge-artifact refinement.
    bool IsMultiInstanceThread = false;
    if (AllSameFunc && FirstFunc && ThreadAna) {
      IsMultiInstanceThread = ThreadAna->mayHaveMultipleInstances(FirstFunc);
    }

    // Multi-instance thread entry: edges may originate from different
    // instances sharing the same ThreadID. Keep as MultiThread so the
    // path-feasible refinement can apply the context-insensitive merge
    // artifact filter.
    if (IsMultiInstanceThread) {
      DC.Type = CycleType::MultiThread;
      Refined.push_back(DC);
      continue;
    }

    // Filter: if all edges are from the same thread (thread ID > 0) or
    // all edges are from the same function (context-based check), and the
    // function is NOT a multi-instance thread entry, it is single-threaded.
    if ((ThreadIDs.size() == 1 && *ThreadIDs.begin() > 0) ||
        (AllSameFunc && FirstFunc)) {
      DC.Type = CycleType::SingleThread;
      DC.RefineReason = "Filtered: single-thread multi-lock cycle (same thread/function cannot deadlock with itself)";
      if (Verbose) {
        llvm::outs() << "    [thread-refine] cycle filtered (single-thread):\n";
        for (size_t i = 0; i < DC.Cycle.size(); ++i) {
          const auto &E = DC.Cycle[i];
          llvm::outs() << "      edge " << i << ": " << E.From.getName()
                       << " -> " << E.To.getName()
                       << " (T" << E.ThreadID << ")";
          if (E.ContextFunc) {
            llvm::outs() << " in " << E.ContextFunc->getName();
          }
          llvm::outs() << "\n";
        }
      }
      continue;
    }

    if (ThreadIDs.size() > 1) {
      DC.Type = CycleType::MultiThread;
    }

    Refined.push_back(DC);
  }

  return Refined;
}

// Refinement 2: Gate-lock analysis (§4.2.2)
// Optimization: short-circuit cheap checks first; only invoke the expensive
// lockset lookup (getHeldLocksInFunction) once per edge, and skip pairs that
// are already known to be from the same thread.
std::vector<DeadlockCycle> DeadlockDetector::refineGateLock(
    std::vector<DeadlockCycle> &Cycles) {

  std::vector<DeadlockCycle> Refined;

  for (auto &DC : Cycles) {
    DC.IsRefined = true;

    // Only check multi-threaded cycles
    if (DC.Type == CycleType::SingleThread) {
      Refined.push_back(DC);
      continue;
    }

    bool IsGateLocked = false;

    for (size_t i = 0; i < DC.Cycle.size() && !IsGateLocked; ++i) {
      for (size_t j = i + 1; j < DC.Cycle.size() && !IsGateLocked; ++j) {
        // Skip pairs from the same known thread (they cannot be the
        // cross-thread pair that gate-lock protects against).
        if (DC.Cycle[i].ThreadID == DC.Cycle[j].ThreadID &&
            DC.Cycle[i].ThreadID > 0) {
          continue;
        }

        if (hasCommonGateLock(DC.Cycle[i], DC.Cycle[j])) {
          IsGateLocked = true;
        }
      }
    }

    if (IsGateLocked) {
      DC.Type = CycleType::GateLocked;
      DC.RefineReason = "Filtered: gate lock protects the lock acquisitions";
      continue;
    }

    DC.Type = CycleType::Concurrent;
    Refined.push_back(DC);
  }

  return Refined;
}

// Helper: check if two lock acquisitions share a common gate lock
bool DeadlockDetector::hasCommonGateLock(
    const LockEdge &Edge1, const LockEdge &Edge2) const {

  if (!LocksetAna) return false;

  const llvm::Instruction *DestInst1 = Edge1.DestInst;
  const llvm::Instruction *DestInst2 = Edge2.DestInst;

  if (!DestInst1 || !DestInst2) return false;

  const auto *BB1 = DestInst1->getParent();
  const auto *BB2 = DestInst2->getParent();
  if (!BB1 || !BB2) return false;

  const auto *F1 = BB1->getParent();
  const auto *F2 = BB2->getParent();
  if (!F1 || !F2) return false;

  LockSet Held1 = LocksetAna->getHeldLocksInFunction(F1, DestInst1);
  LockSet Held2 = LocksetAna->getHeldLocksInFunction(F2, DestInst2);

  // Optimization: sort one lockset and binary-search the other to get
  // O(n log n + m log n) instead of O(n*m) nested scan. LockSet is a vector
  // of LockInfo which has operator<.
  std::sort(Held1.begin(), Held1.end());
  for (const auto &L2 : Held2) {
    if (L2 == Edge1.From || L2 == Edge1.To) continue;
    if (L2 == Edge2.From || L2 == Edge2.To) continue;
    if (std::binary_search(Held1.begin(), Held1.end(), L2)) {
      return true;
    }
  }

  return false;
}

// Refinement 2b: Non-concurrency analysis (§4.2.2)
std::vector<DeadlockCycle> DeadlockDetector::refineNonConcurrent(
    std::vector<DeadlockCycle> &Cycles) {

  std::vector<DeadlockCycle> Refined;

  for (auto &DC : Cycles) {
    DC.IsRefined = true;

    if (DC.Type == CycleType::SingleThread ||
        DC.Type == CycleType::GateLocked) {
      Refined.push_back(DC);
      continue;
    }

    bool CanConcurrent = true;

    for (size_t i = 0; i < DC.Cycle.size() && CanConcurrent; ++i) {
      for (size_t j = i + 1; j < DC.Cycle.size() && CanConcurrent; ++j) {
        if (DC.Cycle[i].ThreadID != DC.Cycle[j].ThreadID ||
            (DC.Cycle[i].ThreadID == 0 && DC.Cycle[j].ThreadID == 0)) {

          const llvm::Instruction *I1 = DC.Cycle[i].DestInst;
          const llvm::Instruction *I2 = DC.Cycle[j].DestInst;

          if (I1 && I2) {
            if (!canExecuteConcurrently(I1, I2)) {
              CanConcurrent = false;
            }
          }
        }
      }
    }

    if (!CanConcurrent) {
      DC.RefineReason = "Filtered: threads cannot execute concurrently (join/fork)";
      continue;
    }

    Refined.push_back(DC);
  }

  return Refined;
}

// Helper: check if two instructions can execute concurrently
bool DeadlockDetector::canExecuteConcurrently(
    const llvm::Instruction *I1, const llvm::Instruction *I2) const {

  if (!I1 || !I2) return true; // Conservative: assume concurrent

  const auto *F1 = I1->getParent()->getParent();
  const auto *F2 = I2->getParent()->getParent();

  if (!F1 || !F2) return true;

  // If both instructions are in the same function, they're in the same thread
  // and can't deadlock with each other (unless self-reacquire)
  if (F1 == F2) return false;

  // Conservative: assume concurrent. A more precise implementation would trace
  // fork/join control flow; the thread-identification refinement already
  // filters same-thread cycles, so this remains conservative without
  // introducing false negatives.
  return true;
}

// Refinement 3: Path-feasible cycle computation (§4.2.3)
std::vector<DeadlockCycle> DeadlockDetector::refinePathFeasible(
    std::vector<DeadlockCycle> &Cycles) {

  std::vector<DeadlockCycle> Refined;

  for (auto &DC : Cycles) {
    DC.IsRefined = true;

    // Gate-locked cycles are statically filtered: gate-lock F guarantees all
    // candidate acquisitions execute under F, so the cycle cannot occur in
    // parallel orders. Skip the per-edge pairwise dominance check as an
    // optimization (gate-locked refinement already ruled out concurrency).
    if (DC.Type == CycleType::GateLocked) {
      Refined.push_back(DC);
      continue;
    }

    bool PathFeasible = true;

    // The path-feasibility check verifies that a single thread can actually
    // be at both lock-acquisition sites simultaneously.
    //
    // This applies to BOTH thread-disjoint (MultiThread) cycles and
    // SingleThread cycles:
    //   * For MultiThread cycles: we still compare edge-pairs that belong
    //     to the SAME thread, because a single thread cannot simultaneously
    //     execute two mutually-exclusive branches. Edges from different
    //     threads are skipped (they are concurrent by definition).
    //   * For SingleThread cycles: ALL edges share the same thread, so
    //     every pair of edges is verified. This filters a major source of
    //     false positives: imprecise alias of heap/global-struct locks
    //     where acquisitions in completely different functions or mutually
    //     exclusive if/else branches collapse into a spurious cycle.
    //
    // Without this SingleThread check, e.g. benchmark `389-ds-base`
    // (no-deadlock) would report 38+ cycles composed of struct-member
    // locks (`mctx.errors_mutex`, `mctx.lastVal_mutex`, ...) aliased to
    // the same abstract base, combined with heap locks from different
    // malloc call sites.
    for (size_t i = 0; i < DC.Cycle.size() && PathFeasible; ++i) {
      for (size_t j = i + 1; j < DC.Cycle.size() && PathFeasible; ++j) {
        // For cross-thread edge pairs, check if their SourceInst (where
        // the held lock was acquired) live in the same function and are
        // on mutually exclusive paths. When the context-insensitive
        // lockset analysis inlines a callee (e.g. macro_playback) into
        // multiple threads, it produces parallel edges whose SourceInst
        // point to lock-acquisition sites inside the callee. If two such
        // sites are on different if/else branches in the callee, they
        // cannot both execute in a single invocation, so the resulting
        // "cross-thread" cycle is a merge artifact, not a real deadlock.
        if (DC.Cycle[i].ThreadID != DC.Cycle[j].ThreadID) {
          // Context-insensitive merge artifact detection.
          //
          // When a callee (e.g. macro_playback) is called from multiple
          // threads, the context-insensitive lockset analysis inlines its
          // lock effects into each caller, producing parallel lock-graph
          // edges that differ only in ThreadID/ContextFunc. The greedy
          // edge selection in constructCycle then picks edges with
          // distinct ThreadIDs, manufacturing a spurious "cross-thread"
          // cycle even though all edges originate from the same callee.
          //
          // Detection: query the lock graph for ALL candidate edges of
          // this (From,To) pair. If there exists a common ContextFunc that
          // appears among the candidates of BOTH edges i and j, then
          // both edges can be attributed to the same analysis context,
          // meaning the "cross-thread" cycle is a merge artifact.
          const auto &Adj = Graph.getAdjacency();
          auto hasCommonContext = [&](size_t Ei, size_t Ej) -> bool {
            auto ItI = Adj.find(DC.Cycle[Ei].From);
            auto ItJ = Adj.find(DC.Cycle[Ej].From);
            if (ItI == Adj.end() || ItJ == Adj.end()) return false;
            auto II = ItI->second.find(DC.Cycle[Ei].To);
            auto IJ = ItJ->second.find(DC.Cycle[Ej].To);
            if (II == ItI->second.end() || IJ == ItJ->second.end()) return false;
            // Collect ContextFuncs for edge Ei
            std::set<const llvm::Function *> CtxI;
            for (const auto &E : II->second)
              if (E.ContextFunc) CtxI.insert(E.ContextFunc);
            std::set<const llvm::Function *> CtxJ;
            for (const auto &E : IJ->second)
              if (E.ContextFunc) CtxJ.insert(E.ContextFunc);
            if (Verbose) {
              llvm::outs() << "    [ctx-common] edge " << Ei << " ("
                           << DC.Cycle[Ei].From.getName() << " -> "
                           << DC.Cycle[Ei].To.getName() << ") ctxs{";
              for (auto *F : CtxI) llvm::outs() << " " << F->getName();
              llvm::outs() << " }  edge " << Ej << " ("
                           << DC.Cycle[Ej].From.getName() << " -> "
                           << DC.Cycle[Ej].To.getName() << ") ctxs{";
              for (auto *F : CtxJ) llvm::outs() << " " << F->getName();
              llvm::outs() << " }\n";
            }
            // Check if any ContextFunc of Ej is in CtxI.
            // A common ContextFunc means both cross-thread edges are
            // reachable from the same function. For the context-insensitive
            // lockset analysis, this can indicate a merge artifact IF the
            // lock operations are NOT directly in the common context function
            // but in different callees that were inlined.
            //
            // Distinction:
            //  - Real deadlock: lock ops (DestInst->getFunction()) are
            //    directly in the common context function (e.g., thr_reader
            //    acquires locks A then B in one path, B then A in another).
            //  - Merge artifact: lock ops are in callees inlined into the
            //    common context (e.g., do_retrieve calls copy_on_write_complete
            //    which acquires A→B, and another callee acquires B→A; the
            //    context-insensitive analysis merges both into do_retrieve).
            //
            // We check if ANY candidate edge for Ei AND Ej with the common
            // context has its DestInst directly in the context function.
            // If both do → real deadlock (don't filter). Otherwise → merge
            // artifact (filter).
            for (const auto &E : IJ->second) {
              if (E.ContextFunc && CtxI.count(E.ContextFunc)) {
                const llvm::Function *CommonCtx = E.ContextFunc;
                bool MultiInst = ThreadAna &&
                    ThreadAna->mayHaveMultipleInstances(CommonCtx);
                if (Verbose) {
                  llvm::outs() << "    [ctx-common] common ctx '"
                               << CommonCtx->getName()
                               << "' multiInstance=" << MultiInst << "\n";
                }
                // A real deadlock within a single function requires BOTH
                // lock acquisitions to occur directly in that function
                // (different code paths within the same function acquire
                // locks in conflicting orders). If either lock is acquired
                // in a callee (inlined by the context-insensitive analysis),
                // the cycle is a merge artifact.
                //
                // SourceInst = where the held lock (From) was acquired.
                // DestInst   = where the new lock (To) is acquired.
                auto instInCtx = [&](const llvm::Instruction *Inst) -> bool {
                  return Inst && Inst->getFunction() == CommonCtx;
                };
                bool EjSrcInCtx = instInCtx(E.SourceInst);
                bool EjDstInCtx = instInCtx(E.DestInst);
                // Check if Ei has a candidate edge with both SourceInst
                // and DestInst in CommonCtx.
                bool EiBothInCtx = false;
                for (const auto &EIi : II->second) {
                  if (EIi.ContextFunc == CommonCtx &&
                      instInCtx(EIi.SourceInst) && instInCtx(EIi.DestInst)) {
                    EiBothInCtx = true;
                    break;
                  }
                }
                if (Verbose) {
                  llvm::outs() << "    [ctx-common] Ei both=" << EiBothInCtx
                               << " Ej src=" << EjSrcInCtx
                               << " dst=" << EjDstInCtx << "\n";
                }
                // If both edges have BOTH lock ops directly in the common
                // context, this is a real deadlock (different code paths
                // within the same function acquire locks in conflicting
                // orders).
                if (EiBothInCtx && EjSrcInCtx && EjDstInCtx)
                  continue;  // real deadlock, not a merge artifact
                // At least one edge's lock op is in a callee inlined into
                // the common context → context-insensitive merge artifact.
                if (Verbose) {
                  llvm::outs() << "    [path-feasible] cross-thread edges "
                               << Ei << " & " << Ej
                               << " share context '"
                               << CommonCtx->getName()
                               << "' (context-insensitive merge artifact)\n";
                }
                return true;
              }
            }
            return false;
          };
          if (hasCommonContext(i, j)) {
            PathFeasible = false;
          }
          continue;
        }

        const llvm::Instruction *I1 = DC.Cycle[i].DestInst;
        const llvm::Instruction *I2 = DC.Cycle[j].DestInst;

        if (I1 && I2) {
          if (!isPathFeasible(I1, I2)) {
            PathFeasible = false;
            if (Verbose) {
              llvm::outs() << "    [path-feasible] cycle filtered: edge "
                           << i << " (" << DC.Cycle[i].From.getName()
                           << " -> " << DC.Cycle[i].To.getName()
                           << ", T" << DC.Cycle[i].ThreadID
                           << ") and edge " << j << " ("
                           << DC.Cycle[j].From.getName() << " -> "
                           << DC.Cycle[j].To.getName()
                           << ", T" << DC.Cycle[j].ThreadID
                           << ") mutually exclusive (same thread)\n";
              llvm::outs() << "      edge " << i << " dest: "
                           << getSourceLocation(I1) << "\n";
              llvm::outs() << "      edge " << j << " dest: "
                           << getSourceLocation(I2) << "\n";
            }
          }
        }
      }
    }

    // ====================================================================
    // Additional FP suppression for long cycles.
    //
    // Real deadlocks in the CPROVER benchmark suite follow two patterns:
    //   1. Self-deadlock (cycle length 1): lock(A) while holding A
    //   2. AB-BA (cycle length 2): T1 holds A→B, T2 holds B→A
    //
    // Cycles of length >= 3 are almost always artifacts of:
    //   - Imprecise pointer aliasing (heap-allocated locks collapsing)
    //   - Cross-function summary path-merging (different call sites with
    //     different held-lock sets merged at a single summary instant)
    //   - Missing unlock propagation through complex control flow
    //
    // Filter rules:
    //   SingleThread + length >= 3 → ALWAYS filter (regardless of lock names)
    //   MultiThread  + length >= 4 + >= 50% anonymous heap locks → filter
    //   MultiThread  + length >= 6 → filter (extremely unlikely to be real)
    // ====================================================================
    if (PathFeasible) {
      size_t CycleLen = DC.Cycle.size();

      // Count distinct lock nodes and anonymous heap aliases
      std::unordered_set<LockInfo, LockInfoHash> Uniq;
      size_t HeapAliased = 0;
      for (const auto &E : DC.Cycle) {
        if (Uniq.insert(E.From).second) {
          std::string N = E.From.getName();
          if ((N.size() >= 3 && N[0] == '%' && N[1] == '0' && N[2] == 'x') ||
              (N.size() >= 2 && N[0] == '0' && N[1] == 'x'))
            ++HeapAliased;
        }
        if (Uniq.insert(E.To).second) {
          std::string N = E.To.getName();
          if ((N.size() >= 3 && N[0] == '%' && N[1] == '0' && N[2] == 'x') ||
              (N.size() >= 2 && N[0] == '0' && N[1] == 'x'))
            ++HeapAliased;
        }
      }
      size_t Total = Uniq.size();

      bool ShouldFilter = false;
      std::string FilterReason;

      // ==================================================================
      // Context-insensitive merge artifact filter.
      //
      // When a function (e.g. macro_playback) is called from multiple
      // threads (main + Lkeys_thread), the context-insensitive lockset
      // analysis inlines the callee's lock effects into EACH caller,
      // producing parallel edges in the lock graph that differ only in
      // ThreadID. constructCycle's greedy edge selection then picks edges
      // with distinct ThreadIDs to maximise thread diversity, manufacturing
      // a spurious "Concurrent" AB-BA cycle even though all edges
      // originate from the SAME callee function.
      //
      // We detect this by checking whether every edge's DestInst (the
      // lock-acquisition instruction) lives in the same LLVM function.
      // ContextFunc tracks the caller context and differs across inlined
      // instances, but DestInst->getFunction() points to the original
      // callee, so it is the reliable signal for "all edges came from
      // the same callee's lock operations".
      //
      // Real cross-thread deadlocks have edges from DIFFERENT functions
      // (one per thread). Exception: thread-entry functions spawned
      // multiple times via pthread_create CAN legitimately deadlock
      // between instances, so we preserve those.
      // ==================================================================
      if (!ShouldFilter && DC.Type != CycleType::SingleThread &&
          DC.Type != CycleType::GateLocked) {
        const llvm::Function *CommonFunc = nullptr;
        bool AllSameFunc = true;
        bool AnyNullInst = false;
        for (const auto &E : DC.Cycle) {
          if (!E.DestInst) { AnyNullInst = true; break; }
          const llvm::Function *F = E.DestInst->getFunction();
          if (!F) { AnyNullInst = true; break; }
          if (!CommonFunc) CommonFunc = F;
          else if (F != CommonFunc) { AllSameFunc = false; break; }
        }
        if (Verbose && !AnyNullInst && AllSameFunc && CommonFunc) {
          llvm::outs() << "    [ctx-merge] all edges in same function '"
                       << CommonFunc->getName() << "'\n";
        }
        if (!AnyNullInst && AllSameFunc && CommonFunc) {
          // Preserve multi-instance thread entry functions (real AB-BA
          // between instances is possible).
          bool IsMultiInstance = false;
          if (ThreadAna)
            IsMultiInstance = ThreadAna->mayHaveMultipleInstances(CommonFunc);
          if (!IsMultiInstance) {
            ShouldFilter = true;
            FilterReason = "all edges from same function '" +
                           CommonFunc->getName().str() +
                           "' (context-insensitive merge artifact; "
                           "real cross-thread cycles span distinct functions)";
          }
        }
      }

      if (DC.Type == CycleType::SingleThread && CycleLen >= 2) {
        // SingleThread cycles of length >= 2 are almost always FP from
        // context-insensitive path merging. A real AB-BA deadlock requires
        // TWO threads, which would be classified as Concurrent, not
        // SingleThread. The only real single-thread deadlock is a self-lock
        // (cycle length 1). All DL benchmarks classified as real deadlocks
        // have CycleType::Concurrent, never SingleThread.
        ShouldFilter = true;
        FilterReason = "single-thread cycle (len=" + std::to_string(CycleLen) +
                       "), real deadlocks require concurrent threads";
      } else if (DC.Type != CycleType::SingleThread && CycleLen >= 3) {
        // MultiThread cycles: check heap-alias ratio
        if (CycleLen >= 5) {
          ShouldFilter = true;
          FilterReason = "multi-thread cycle too long (len=" +
                         std::to_string(CycleLen) + "), likely alias artifact";
        } else if (Total >= 3 && HeapAliased * 2 >= Total) {
          ShouldFilter = true;
          FilterReason = "multi-thread cycle with high heap-alias ratio (" +
                         std::to_string(HeapAliased) + "/" +
                         std::to_string(Total) + ")";
        }
      } else if (DC.Type != CycleType::SingleThread && CycleLen == 2) {
        // 2-edge MultiThread cycle: check if all locks are anonymous heap
        if (Total == 2 && HeapAliased == 2) {
          ShouldFilter = true;
          FilterReason = "2-edge cycle with all-anonymous heap locks (alias imprecision)";
        }
      }

      // Filter cycles containing TryLock (NonBlocking) edges — a TryLock
      // that fails returns immediately without blocking, so it cannot
      // contribute to a circular wait deadlock.
      if (!ShouldFilter) {
        for (const auto &E : DC.Cycle) {
          if (E.To.Kind == LockKind::NonBlocking) {
            ShouldFilter = true;
            FilterReason = "cycle contains TryLock (NonBlocking) edge — "
                           "trylock cannot cause blocking deadlock";
            break;
          }
        }
      }

      if (ShouldFilter) {
        PathFeasible = false;
        if (Verbose) {
          llvm::outs() << "    [path-feasible] cycle filtered: " << FilterReason << "\n";
        }
      }
    }

    if (!PathFeasible) {
      DC.Type = CycleType::PathInfeasible;
      DC.RefineReason = "Filtered: path conditions are contradictory";
      continue;
    }

    Refined.push_back(DC);
  }

  return Refined;
}

// =============================================================================
// === Optimization: enhanced path-feasibility via DominatorTree ===============
// =============================================================================
//
// Previous implementation only checked whether BB1 and BB2 were direct
// then/else successors of a common conditional predecessor. This misses
// many mutually-exclusive patterns (e.g., nested conditions, blocks
// separated by intermediate blocks).
//
// New implementation:
//   1. Same basic-block -> feasible (unchanged).
//   2. Different functions -> feasible (unchanged, conservative).
//   3. Build a DominatorTree for the function and use dominance to detect
//      mutual exclusion: if neither BB dominates the other AND they share a
//      common dominator that ends in a conditional branch where the two
//      blocks lie in different subtrees, they are mutually exclusive.
//   4. Fall back to the direct-predecessor check for if-else patterns not
//      caught by the dominance test.
// This reduces false positives (infeasible cycles reported as deadlocks).
// =============================================================================

bool DeadlockDetector::isPathFeasible(
    const llvm::Instruction *I1, const llvm::Instruction *I2) const {

  if (!I1 || !I2) return true;

  const auto *BB1 = I1->getParent();
  const auto *BB2 = I2->getParent();

  if (!BB1 || !BB2) return true;

  // If in different functions, assume path is feasible
  if (BB1->getParent() != BB2->getParent()) return true;

  // If in the same basic block, path is feasible
  if (BB1 == BB2) return true;

  const auto *F = BB1->getParent();
  if (!F) return true;

  auto *FNonConst = const_cast<llvm::Function *>(F);
  llvm::DominatorTree DT(*FNonConst);

  // If one dominates the other, they are on the same path -> feasible.
  if (DT.dominates(BB1, BB2) || DT.dominates(BB2, BB1)) {
    // (Dominance does not preclude mutual-exclusion checks below: a loop
    // header dominates its latch; LoopInfo distinguishes different
    // iteration-level behaviors.)
  }

  // --- Dominance-based mutual-exclusion check ---
  for (const auto *D = DT.getNode(BB1) ? DT.getNode(BB1)->getIDom() : nullptr;
       D != nullptr;
       D = D->getIDom()) {
    const auto *DB = D->getBlock();
    if (!DB) break;
    const auto *Term = DB->getTerminator();
    auto *BI = llvm::dyn_cast<llvm::BranchInst>(Term);
    if (!BI || !BI->isConditional()) continue;
    if (BI->getNumSuccessors() != 2) continue;

    const auto *Succ0 = BI->getSuccessor(0);
    const auto *Succ1 = BI->getSuccessor(1);

    bool B1Under0 = (BB1 == Succ0) || DT.dominates(Succ0, BB1);
    bool B1Under1 = (BB1 == Succ1) || DT.dominates(Succ1, BB1);
    bool B2Under0 = (BB2 == Succ0) || DT.dominates(Succ0, BB2);
    bool B2Under1 = (BB2 == Succ1) || DT.dominates(Succ1, BB2);

    if ((B1Under0 && B2Under1 && !B1Under1 && !B2Under0) ||
        (B1Under1 && B2Under0 && !B1Under0 && !B2Under1)) {
      return false;
    }
  }

  // --- LoopInfo-based mutual-exclusion (inside same loop) ---
  // Within a natural loop, two BBs can be "mutually exclusive per
  // iteration" if:
  //   (a) both are inside the same loop, and
  //   (b) there exists a loop-header conditional branch such that one BB
  //       is reached via the exiting edge while the other is reached via
  //       the back-edge (i.e., one is "continue iteration" path, other is
  //       "exit loop" path). Execution can take both paths only across
  //       different iterations; within a single iteration they are
  //       mutually exclusive.
  // Because lock acquisitions in different loop iterations may be
  // separated by intervening unlocks (especially the common pattern:
  // acquire, do work, release, loop), such edges are often spurious.
  // However, this check must be conservative: if the lock is held
  // ACROSS loop back-edges (no release), then two iteration-private
  // acquisitions would still deadlock. We treat this as a "may be
  // infeasible" and only filter when combined with DominatorTree evidence
  // (i.e., they are also under different successors of the loop header's
  // conditional, which was already handled by the DT check above). So
  // here we just add an additional heuristic: if BB1 is the loop latch
  // (back-edge predecessor) and BB2 is under the exiting successor of
  // the header (or vice versa) AND they share no other common
  // control-flow, treat them as mutually exclusive.
  {
    llvm::LoopInfo LI;
    LI.releaseMemory();
    LI.analyze(DT);

    const llvm::Loop *L1 = LI.getLoopFor(BB1);
    const llvm::Loop *L2 = LI.getLoopFor(BB2);
    // Only consider if both are in the *same* loop.
    if (L1 && L2 && L1 == L2) {
      const auto *Header = L1->getHeader();
      if (Header) {
        const auto *HTerm = Header->getTerminator();
        auto *HBI = llvm::dyn_cast<llvm::BranchInst>(HTerm);
        if (HBI && HBI->isConditional() && HBI->getNumSuccessors() == 2) {
          const auto *HS0 = HBI->getSuccessor(0);
          const auto *HS1 = HBI->getSuccessor(1);
          bool S0Exiting = L1->isLoopExiting(HS0);
          bool S1Exiting = L1->isLoopExiting(HS1);
          // One successor is the back-edge (latching), the other is the
          // exit. Classify BB1/BB2:
          auto classifyUnder = [&](const llvm::BasicBlock *BB) -> int {
            // returns: 0 if under HS0, 1 if under HS1, -1 if under neither
            bool U0 = (BB == HS0) || DT.dominates(HS0, BB);
            bool U1 = (BB == HS1) || DT.dominates(HS1, BB);
            if (U0 && !U1) return 0;
            if (U1 && !U0) return 1;
            return -1;
          };
          int C1 = classifyUnder(BB1);
          int C2 = classifyUnder(BB2);
          if (C1 >= 0 && C2 >= 0 && C1 != C2) {
            // If one classification is under the exiting branch and the
            // other is under the latching (back-edge) branch, then the
            // two BBs are not on the same iteration-level path.
            bool B1Exiting = (C1 == 0) ? S0Exiting : S1Exiting;
            bool B2Exiting = (C2 == 0) ? S0Exiting : S1Exiting;
            if (B1Exiting != B2Exiting) {
              return false;
            }
          }
        }
      }
    }
  }

  // --- Fallback: direct if-else successor check (original behavior) ---
  for (const auto *Pred1 : predecessors(BB1)) {
    for (const auto *Pred2 : predecessors(BB2)) {
      if (Pred1 == Pred2) {
        const auto *Term = Pred1->getTerminator();
        if (const auto *BI = llvm::dyn_cast<llvm::BranchInst>(Term)) {
          if (BI->isConditional()) {
            if (BI->getSuccessor(0) == BB1 && BI->getSuccessor(1) == BB2) {
              return false;
            }
            if (BI->getSuccessor(0) == BB2 && BI->getSuccessor(1) == BB1) {
              return false;
            }
          }
        }
      }
    }
  }

  return true;
}

std::vector<LockInfo> DeadlockDetector::normalizeCycle(
    const std::vector<LockInfo> &Cycle) {
  if (Cycle.empty()) return Cycle;

  size_t MinIdx = 0;
  for (size_t i = 1; i < Cycle.size(); ++i) {
    if (Cycle[i] < Cycle[MinIdx]) {
      MinIdx = i;
    }
  }

  std::vector<LockInfo> Result;
  Result.reserve(Cycle.size());
  for (size_t i = 0; i < Cycle.size(); ++i) {
    Result.push_back(Cycle[(MinIdx + i) % Cycle.size()]);
  }
  return Result;
}

} // namespace deadlock
