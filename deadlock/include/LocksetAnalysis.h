#ifndef DEADLOCK_LOCKSET_ANALYSIS_H
#define DEADLOCK_LOCKSET_ANALYSIS_H

#include "LockRepresentation.h"
#include "LockGraph.h"
#include "ConcurrencyModel.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include <map>
#include <vector>
#include <set>

namespace deadlock {

struct LocksetState {
  LockSet HeldLocks;
  // Frama-C style: set of locks that have been released along this path.
  // Used to avoid spurious A->B edges when A is released *before* B is
  // acquired on the same execution path.
  LockSet ReleasedLocks;
  std::string CallStack;

  LocksetState() = default;
  LocksetState(const LockSet &Locks, const std::string &CS = "")
    : HeldLocks(Locks), CallStack(CS) {}
  LocksetState(const LockSet &Locks, const LockSet &Rel,
               const std::string &CS = "")
    : HeldLocks(Locks), ReleasedLocks(Rel), CallStack(CS) {}
};

struct FunctionLocksetSummary {
  std::vector<LocksetState> ExitStates;
  bool HasReturn = false;
  // Peahen-style: lock summary sequence tracking acquire/release order
  struct LockAction {
    bool IsAcquire; // true = acquire, false = release
    LockInfo Lock;
    const llvm::Instruction *Inst;
  };
  std::vector<LockAction> LockActions;
};

class LocksetAnalysis {
public:
  explicit LocksetAnalysis(const llvm::Module &M);

  void run();

  const LockGraph &getLockGraph() const { return LG; }

  std::map<const llvm::Function *, FunctionLocksetSummary> &getSummaries() {
    return FunctionSummaries;
  }

  const std::map<const llvm::Function *, FunctionLocksetSummary> &
  getSummaries() const { return FunctionSummaries; }

  LockSet getHeldLocksAt(const llvm::Instruction *I) const;

  bool hasLockAt(const llvm::Instruction *I, const LockInfo &Lock) const;

  // Peahen-style: get held locks at a specific instruction in a specific function
  LockSet getHeldLocksInFunction(const llvm::Function *F,
                                  const llvm::Instruction *I) const;

  // Peahen-style: check if a lock is held when acquiring another lock
  bool isLockHeldWhen(const LockInfo &Held, const LockInfo &Acquiring,
                     const llvm::Instruction *AcquireInst) const;

  // Peahen-style: get the thread ID for a function
  unsigned getThreadIDForFunction(const llvm::Function *F) const;

  // Peahen-style: set thread mapping
  void setThreadMapping(const std::map<const llvm::Function *, unsigned> &TM) {
    ThreadMapping = TM;
  }

  void setVerbose(bool V) { Verbose = V; }

  // === Transitive lock-effect summary public types & helpers ===
  // These are exposed so downstream passes (e.g. double-lock dedicated pass
  // in DeadlockDetector) can reuse the wrapper-aware classification and the
  // precise lock-resolution machinery without duplicating implementation.
  struct LockEffect {
    ConcurrencyOp Op = ConcurrencyOp::None;
    int ArgIndex = -1;                 // -1 = not an argument
    const llvm::Value *Source = nullptr;  // global/alloca when ArgIndex < 0
    LockKind Kind = LockKind::Blocking;
    bool operator==(const LockEffect &O) const {
      return Op == O.Op && ArgIndex == O.ArgIndex && Source == O.Source &&
             Kind == O.Kind;
    }
  };

  // Build a proper LockInfo from a lock operand, tracing through GEP/bitcast.
  LockInfo resolveLockInfo(const llvm::Value *V,
                           const llvm::Instruction *I,
                           LockKind Kind = LockKind::Blocking) const;

  // Classify a call using the precomputed lock-effects. Returns a non-None
  // ConcurrencyCallInfo if the callee has known lock-effects. If EffectsOut
  // is non-null, the resolved effects (with the actual lock source from the
  // caller's context) are written into the vector.
  ConcurrencyCallInfo classifyWrapperCall(
      const llvm::CallBase *CB,
      std::vector<LockEffect> *EffectsOut = nullptr) const;

  // Get per-function instruction-level released sets (used by DeadlockDetector
  // refineGateLock and double-lock detection to compute effective held-sets).
  const std::map<const llvm::Function *,
                 std::map<const llvm::Instruction *, LockSet>> &
  getFunctionInstReleased() const { return FunctionInstReleased; }

  // Get per-function instruction-level held sets (public accessor for the
  // mapping already populated during analyzeFunction).
  const std::map<const llvm::Function *,
                 std::map<const llvm::Instruction *, LockSet>> &
  getFunctionInstLocks() const { return FunctionInstLocks; }

private:
  const llvm::Module &Mod;
  LockGraph LG;

  std::map<const llvm::Function *, FunctionLocksetSummary> FunctionSummaries;

  // Peahen-style: thread ID mapping (function -> thread ID)
  std::map<const llvm::Function *, unsigned> ThreadMapping;

  struct BlockState {
    std::map<const llvm::Instruction *, LockSet> InstLocks;
    std::map<const llvm::Instruction *, LockSet> InstReleased; // per-inst released
    std::map<const llvm::BasicBlock *, LockSet> PredLocks;
    std::map<const llvm::BasicBlock *, LockSet> PredReleased; // pred released
    LockSet ExitLock;
    LockSet ExitReleased;
  };

  std::map<const llvm::BasicBlock *, BlockState> BlockStates;

  // Peahen-style: store per-function instruction-to-lockset mapping
  std::map<const llvm::Function *, std::map<const llvm::Instruction *, LockSet>>
      FunctionInstLocks;
  // Per-function instruction released-set mapping (for gate-lock / edge pruning)
  std::map<const llvm::Function *, std::map<const llvm::Instruction *, LockSet>>
      FunctionInstReleased;

  bool Verbose = false;

  // === Transitive lock-effect analysis (implementation details) ===
  // The public LockEffect struct is declared above; here we store the
  // per-function summary table populated by computeFunctionLockEffects().
  std::map<const llvm::Function *, std::vector<LockEffect>> FunctionLockEffects;

  // Compute transitive lock-effects for every function in the module.
  // Called once at the start of run().
  void computeFunctionLockEffects();

  // Resolve the source of a lock operand in the context of function F.
  // Returns: {ArgIndex, Source} where ArgIndex >= 0 means "F's arg ArgIndex"
  // and Source != nullptr means a global/local Value.
  std::pair<int, const llvm::Value *> resolveLockSourceInFunction(
      const llvm::Value *V, const llvm::Function *F) const;

  void analyzeFunction(const llvm::Function *F);

  LockSet analyzeBlock(const llvm::BasicBlock *BB,
                       const LockSet &EntryLocks,
                       const llvm::Function *F);

  LockSet processInstruction(const llvm::Instruction *I,
                              const LockSet &CurrentLocks,
                              const llvm::Function *F);

  LockSet getLockOperand(const llvm::Value *V,
                         const llvm::Instruction *I) const;

  void updateLockGraph(const LockSet &HeldLocks,
                       const LockSet &NewLocks,
                       const llvm::Instruction *I);

  // Peahen-style: update lock graph with context info
  void updateLockGraphContext(const LockSet &HeldLocks,
                               const LockSet &NewLocks,
                               const llvm::Instruction *LockInst,
                               const llvm::Function *F);

  LockSet resolveLockValue(const llvm::Value *V,
                            const llvm::Instruction *I) const;

  // === Optimization: proper pointer analysis for lock identity ===
  // The previous resolveLockValue was a no-op: it used the raw Value* as the
  // lock base. This fails for:
  //   - Global variables accessed via bitcast/GEP ConstantExpr (e.g. &mutex)
  //   - Struct field accesses via GetElementPtrInst (e.g. &obj->lock)
  //   - Bitcasts between pointer types
  //   - Stack-allocated mutexes via alloca
  //
  // The new implementation traces through GEP, bitcast, and ConstantExpr to
  // find the underlying allocation (GlobalVariable or AllocaInst) and computes
  // the byte offset. This gives precise lock identity, unifying all access
  // paths to the same lock and distinguishing different locks in the same
  // allocation. This is essential for both correctness (no spurious edges
  // between "different" values that are actually the same lock) and
  // completeness (no missing edges because the same lock was accessed via
  // different pointer expressions).

  // Resolve a lock pointer to its base allocation and byte offset.
  // Returns the base Value* (GlobalVariable, AllocaInst, or the value itself
  // if no further tracing is possible) and the accumulated offset.
  std::pair<const llvm::Value *, int64_t> getBaseAndOffset(
      const llvm::Value *V) const;
};

} // namespace deadlock

#endif
