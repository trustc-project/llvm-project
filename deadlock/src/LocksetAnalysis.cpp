#include "LocksetAnalysis.h"
#include "ConcurrencyModel.h"
#include "Utils.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include <algorithm>
#include <queue>
#include <chrono>
#include <utility>

namespace deadlock {

LocksetAnalysis::LocksetAnalysis(const llvm::Module &M) : Mod(M) {}

static bool functionHasLockOps(const llvm::Function *F) {
  if (!F || F->isDeclaration()) return false;
  for (const auto &BB : F->getBasicBlockList()) {
    for (const auto &I : BB) {
      if (const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I)) {
        const auto *Callee = CB->getCalledFunction();
        if (!Callee) {
          if (CB->isIndirectCall()) {
            if (const auto *Fptr = CB->getCalledOperand()) {
              if (const auto *F = llvm::dyn_cast<llvm::Function>(Fptr)) {
                Callee = F;
              } else if (const auto *GA = llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
                Callee = llvm::dyn_cast<llvm::Function>(GA->getAliasee());
              }
            }
          }
        }
        if (Callee) {
          auto Info = ConcurrencyModel::getInstance().classifyCall(Callee);
          if (Info.Op == ConcurrencyOp::Lock ||
              Info.Op == ConcurrencyOp::ReadLock ||
              Info.Op == ConcurrencyOp::WriteLock ||
              Info.Op == ConcurrencyOp::TimedLock ||
              Info.Op == ConcurrencyOp::TryLock ||
              Info.Op == ConcurrencyOp::TryReadLock ||
              Info.Op == ConcurrencyOp::TryWriteLock ||
              Info.Op == ConcurrencyOp::Unlock ||
              Info.Op == ConcurrencyOp::ThreadCreate ||
              Info.Op == ConcurrencyOp::ConditionWait ||
              Info.Op == ConcurrencyOp::ConditionSignal ||
              Info.Op == ConcurrencyOp::ConditionBroadcast) {
            return true;
          }
        }
      }
    }
  }
  return false;
}

void LocksetAnalysis::run() {
  // First, compute transitive lock-effects for every function. This
  // recognizes wrapper functions (e.g. glfwLockMutex -> pthread_mutex_lock)
  // and lets the subsequent lockset analysis treat their call sites as
  // lock/unlock operations on the actual argument.
  computeFunctionLockEffects();

  std::set<const llvm::Function *> Visited;
  std::vector<const llvm::Function *> FunctionsWithLocks;

  for (const auto &F : Mod) {
    if (F.isDeclaration()) continue;
    if (functionHasLockOps(&F) || FunctionLockEffects.count(&F)) {
      FunctionsWithLocks.push_back(&F);
    }
  }

  if (FunctionsWithLocks.empty()) return;

  std::set<const llvm::Function *> LockFuncsSet(
      FunctionsWithLocks.begin(), FunctionsWithLocks.end());

  for (const auto *F : FunctionsWithLocks) {
    analyzeFunction(F);
    Visited.insert(F);
  }

  for (const auto &F : Mod) {
    if (F.isDeclaration()) continue;
    if (!Visited.count(&F)) {
      bool CallsLockFunc = false;
      for (const auto &BB : F.getBasicBlockList()) {
        for (const auto &I : BB) {
          if (const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I)) {
            const auto *Callee = CB->getCalledFunction();
            if (Callee && LockFuncsSet.count(Callee)) {
              CallsLockFunc = true;
              break;
            }
            // Also recognize wrapper calls via the lock-effect summary.
            if (Callee && FunctionLockEffects.count(Callee)) {
              CallsLockFunc = true;
              break;
            }
          }
        }
        if (CallsLockFunc) break;
      }
      if (CallsLockFunc) {
        analyzeFunction(&F);
      }
    }
  }
}

// =============================================================================
// === Transitive lock-effect analysis =========================================
// =============================================================================
//
// Computes, for each non-declaration function F in the module, a summary of
// F's "lock effects": the set of (Op, source, Kind) tuples describing which
// locks F (transitively) acquires or releases. Sources can be:
//   - One of F's arguments (ArgIndex >= 0)
//   - A global variable or local allocation reachable from F's body
//
// The analysis is a simple worklist-based fixed-point:
//   1. Initialize by scanning every function for *direct* calls to known
//      lock/unlock primitives. For each such call, record the source of the
//      lock operand in F's context (arg index or global/local Value).
//   2. Iterate: for every (F, G) call edge, propagate G's argument-effects
//      back into F (mapping G.arg_i to the actual value passed at the call
//      site), and propagate G's global-effects directly into F.
//   3. Stop when no function's effect set changes.
//
// This is conservative (over-approximates paths) and incomplete (effects on
// dynamically-loaded pointers are not traced), but it suffices to recognize
// common wrapper patterns seen in real benchmarks.
// =============================================================================

void LocksetAnalysis::computeFunctionLockEffects() {
  // Collect all non-declaration functions in the module.
  std::vector<const llvm::Function *> AllFuncs;
  for (const auto &F : Mod) {
    if (!F.isDeclaration()) AllFuncs.push_back(&F);
  }

  // Step 1: Initialize with direct calls to lock/unlock primitives.
  for (const auto *F : AllFuncs) {
    auto &Effects = FunctionLockEffects[F];
    for (const auto &BB : F->getBasicBlockList()) {
      for (const auto &I : BB) {
        const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I);
        if (!CB) continue;
        const auto *Callee = CB->getCalledFunction();
        if (!Callee) {
          // Try indirect call resolution (function pointer / global alias).
          if (CB->isIndirectCall()) {
            if (const auto *Fptr = CB->getCalledOperand()) {
              if (const auto *F2 = llvm::dyn_cast<llvm::Function>(Fptr)) {
                Callee = F2;
              } else if (const auto *GA =
                             llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
                Callee = llvm::dyn_cast<llvm::Function>(GA->getAliasee());
              }
            }
          }
        }
        if (!Callee) continue;

        auto Info = ConcurrencyModel::getInstance().classifyCall(Callee);
        if (Info.Op != ConcurrencyOp::Lock &&
            Info.Op != ConcurrencyOp::Unlock &&
            Info.Op != ConcurrencyOp::ReadLock &&
            Info.Op != ConcurrencyOp::WriteLock &&
            Info.Op != ConcurrencyOp::TryLock &&
            Info.Op != ConcurrencyOp::TryReadLock &&
            Info.Op != ConcurrencyOp::TryWriteLock &&
            Info.Op != ConcurrencyOp::TimedLock &&
            Info.Op != ConcurrencyOp::ConditionWait &&
            Info.Op != ConcurrencyOp::ConditionSignal &&
            Info.Op != ConcurrencyOp::ConditionBroadcast) {
          continue;
        }

        // Condition variable operations use CondArgIndex (not LockArgIndex).
        unsigned LockArgIdx = Info.CondArgIndex;
        if (Info.Op == ConcurrencyOp::Lock ||
            Info.Op == ConcurrencyOp::Unlock ||
            Info.Op == ConcurrencyOp::ReadLock ||
            Info.Op == ConcurrencyOp::WriteLock ||
            Info.Op == ConcurrencyOp::TryLock ||
            Info.Op == ConcurrencyOp::TryReadLock ||
            Info.Op == ConcurrencyOp::TryWriteLock ||
            Info.Op == ConcurrencyOp::TimedLock) {
          LockArgIdx = Info.LockArgIndex;
        }

        // NOTE: ConcurrencyModel stores argument indices as *call-site
        // argument positions* (0 = first user-visible argument). LLVM's
        // CallBase stores the callee at operand 0, so call-site argument N
        // is at operand N+1. We use getArgOperand(N)/arg_size() which are
        // the correct, future-proof APIs (they also handle indirect calls
        // where the callee operand may be different shapes).
        if (CB->arg_size() <= LockArgIdx) continue;
        const auto *LockArg = CB->getArgOperand(LockArgIdx);
        if (!LockArg) continue;

        auto [ResolvedArgIdx, Source] = resolveLockSourceInFunction(LockArg, F);

        LockEffect E;
        E.Op = Info.Op;
        E.ArgIndex = ResolvedArgIdx;
        E.Source = Source;
        // Determine LockKind from Op
        switch (Info.Op) {
          case ConcurrencyOp::ReadLock: E.Kind = LockKind::ReadLock; break;
          case ConcurrencyOp::WriteLock: E.Kind = LockKind::WriteLock; break;
          case ConcurrencyOp::TryLock:
          case ConcurrencyOp::TryReadLock:
          case ConcurrencyOp::TryWriteLock:
            E.Kind = LockKind::NonBlocking; break;
          case ConcurrencyOp::ConditionWait:
          case ConcurrencyOp::ConditionSignal:
          case ConcurrencyOp::ConditionBroadcast:
            E.Kind = LockKind::ConditionVar; break;
          default: E.Kind = LockKind::Blocking; break;
        }

        // Avoid duplicates
        if (std::find(Effects.begin(), Effects.end(), E) == Effects.end()) {
          Effects.push_back(E);
        }
      }
    }
    if (Effects.empty()) {
      FunctionLockEffects.erase(F);  // No effects -> not a wrapper.
    }
  }

  // Step 2: Propagate effects transitively through call edges.
  bool Changed = true;
  unsigned MaxIters = 50;  // Cap iterations to ensure termination.
  while (Changed && MaxIters-- > 0) {
    Changed = false;
    for (const auto *F : AllFuncs) {
      for (const auto &BB : F->getBasicBlockList()) {
        for (const auto &I : BB) {
          const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I);
          if (!CB) continue;
          const auto *Callee = CB->getCalledFunction();
          if (!Callee) {
            if (CB->isIndirectCall()) {
              if (const auto *Fptr = CB->getCalledOperand()) {
                if (const auto *F2 = llvm::dyn_cast<llvm::Function>(Fptr)) {
                  Callee = F2;
                } else if (const auto *GA =
                               llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
                  Callee = llvm::dyn_cast<llvm::Function>(GA->getAliasee());
                }
              }
            }
          }
          if (!Callee) continue;
          // Skip direct primitive calls (already handled in Step 1).
          auto Info = ConcurrencyModel::getInstance().classifyCall(Callee);
          if (Info.Op != ConcurrencyOp::None) continue;

          auto CalleeIt = FunctionLockEffects.find(Callee);
          if (CalleeIt == FunctionLockEffects.end()) continue;
          const auto &CalleeEffects = CalleeIt->second;

          auto &FEffects = FunctionLockEffects[F];
          for (const auto &CE : CalleeEffects) {
            LockEffect NE;
            NE.Op = CE.Op;
            NE.Kind = CE.Kind;

            if (CE.ArgIndex >= 0) {
              // CE operates on Callee's arg CE.ArgIndex. Map it to the
              // actual value passed at this call site, then resolve to
              // F's context. Callee arg N = call-site arg N.
              if (CB->arg_size() <= (unsigned)CE.ArgIndex) continue;
              const auto *ActVal = CB->getArgOperand(CE.ArgIndex);
              if (!ActVal) continue;
              auto [AIdx, Src] = resolveLockSourceInFunction(ActVal, F);
              NE.ArgIndex = AIdx;
              NE.Source = Src;
            } else {
              // CE operates on a global/local; propagate unchanged.
              NE.ArgIndex = -1;
              NE.Source = CE.Source;
            }

            if (std::find(FEffects.begin(), FEffects.end(), NE) ==
                FEffects.end()) {
              FEffects.push_back(NE);
              Changed = true;
            }
          }
        }
      }
    }
  }

  // Clean up empty effect lists.
  for (auto it = FunctionLockEffects.begin(); it != FunctionLockEffects.end();) {
    if (it->second.empty()) {
      it = FunctionLockEffects.erase(it);
    } else {
      ++it;
    }
  }

  // Verbose: dump lock-effects per function.
  if (Verbose) {
    llvm::outs() << "  Function lock-effects:\n";
    for (const auto &KV : FunctionLockEffects) {
      llvm::outs() << "    " << KV.first->getName() << ": " << KV.second.size() << " effects\n";
      for (const auto &E : KV.second) {
        llvm::outs() << "      Op=" << (int)E.Op << " ArgIdx=" << E.ArgIndex
                     << " Source=";
        if (E.Source) {
          std::string S;
          llvm::raw_string_ostream OS(S);
          E.Source->printAsOperand(OS, false);
          llvm::outs() << OS.str();
        } else {
          llvm::outs() << "<null>";
        }
        llvm::outs() << "\n";
      }
    }
  }
}

// Resolve the source of a lock operand V in the context of function F.
// Returns {ArgIndex, Source}:
//   - If V (after stripping GEP/bitcast) is one of F's formal arguments,
//     returns {arg_index, nullptr}.
//   - If V (after stripping) is a GlobalVariable or AllocaInst, returns
//     {-1, that_value}.
//   - Otherwise returns {-1, V_stripped} where V_stripped may be a load or
//     other untraceable value. In this case the caller is conservative and
//     skips the effect.
std::pair<int, const llvm::Value *>
LocksetAnalysis::resolveLockSourceInFunction(const llvm::Value *V,
                                              const llvm::Function *F) const {
  if (!V || !F) return {-1, nullptr};

  // Debug-info (-g) emits a common pattern where each function argument is
  // stored into a stack slot (alloca) at function entry, and then loaded
  // back whenever the argument is used:
  //   %slot = alloca i8*
  //   store i8* %arg, i8** %slot
  //   %v = load i8*, i8** %slot
  //   %w = bitcast i8* %v to <T>   // (often combined with the load)
  //   call @pthread_mutex_lock(<T> %w)
  // To recover the underlying argument from such a load, we trace through
  // the alloca to find the value stored.
  //
  // The trace handles two shapes:
  //   (a) V is itself a LoadInst (direct shape).
  //   (b) V is a BitCast/GEP/AddrSpaceCast of a LoadInst (indirect shape,
  //       very common when the lock primitive expects a different pointer
  //       type than i8*). We strip the pointer-adjusting ops first.
  auto traceThroughDebugSlot = [](const llvm::Value *V) -> const llvm::Value * {
    // Strip bitcast / addr-space-cast / GEP to find an underlying LoadInst.
    // This is a bounded strip (we don't recurse forever): we stop as soon as
    // we hit something that isn't a pointer-adjusting operator.
    const llvm::Value *Stripped = V;
    while (Stripped) {
      if (auto *BC = llvm::dyn_cast<llvm::BitCastOperator>(Stripped)) {
        Stripped = BC->getOperand(0);
        continue;
      }
      if (auto *ASC = llvm::dyn_cast<llvm::AddrSpaceCastOperator>(Stripped)) {
        Stripped = ASC->getOperand(0);
        continue;
      }
      // Note: do NOT strip GEP here - a GEP applied to a load is a field
      // select on the loaded pointer, not a pointer-to-the-slot adjustment.
      break;
    }
    auto *LI = llvm::dyn_cast<llvm::LoadInst>(Stripped);
    if (!LI) return V;
    const llvm::Value *PtrOp = LI->getPointerOperand();
    if (!PtrOp) return V;
    // Strip GEP/bitcast on the pointer operand.
    while (PtrOp) {
      if (auto *BC = llvm::dyn_cast<llvm::BitCastOperator>(PtrOp)) {
        PtrOp = BC->getOperand(0);
        continue;
      }
      if (auto *GEP = llvm::dyn_cast<llvm::GEPOperator>(PtrOp)) {
        PtrOp = GEP->getPointerOperand();
        continue;
      }
      break;
    }
    auto *AI = llvm::dyn_cast<llvm::AllocaInst>(PtrOp);
    if (!AI) return V;

    // Look for StoreInst's to AI. If exactly one stores a function argument
    // (or any non-load value), return that stored value.
    const llvm::Value *StoredValue = nullptr;
    int StoreCount = 0;
    bool Conflicting = false;
    for (auto *User : AI->users()) {
      auto *SI = llvm::dyn_cast<llvm::StoreInst>(User);
      if (!SI) continue;
      if (SI->getPointerOperand() != AI) continue;
      StoreCount++;
      const llvm::Value *SV = SI->getValueOperand();
      // Skip stores of loads from the same slot (self-update / param copy).
      if (auto *LoadSV = llvm::dyn_cast<llvm::LoadInst>(SV)) {
        if (auto *LoadPtr = LoadSV->getPointerOperand()) {
          const llvm::Value *LoadPtrStripped = LoadPtr;
          while (LoadPtrStripped) {
            if (auto *BC = llvm::dyn_cast<llvm::BitCastOperator>(LoadPtrStripped)) {
              LoadPtrStripped = BC->getOperand(0);
              continue;
            }
            if (auto *GEP = llvm::dyn_cast<llvm::GEPOperator>(LoadPtrStripped)) {
              LoadPtrStripped = GEP->getPointerOperand();
              continue;
            }
            break;
          }
          if (LoadPtrStripped == AI) continue;  // self-load; skip
        }
      }
      if (StoredValue && SV != StoredValue) {
        Conflicting = true;
        break;
      }
      StoredValue = SV;
    }
    if (Conflicting || StoreCount == 0 || !StoredValue) return V;
    return StoredValue;
  };

  // First, trace through any debug-info parameter slot to recover the
  // underlying argument (or whatever value was stored).
  V = traceThroughDebugSlot(V);

  // Strip GEP/bitcast/const-expr to find the base value.
  auto [Base, Offset] = getBaseAndOffset(V);
  if (!Base) Base = V;
  (void)Offset;

  // Is Base one of F's arguments?
  unsigned ArgIdx = 0;
  for (const auto &Arg : F->args()) {
    if (&Arg == Base) return {(int)ArgIdx, nullptr};
    ++ArgIdx;
  }

  // Is Base a GlobalVariable or AllocaInst?
  if (llvm::isa<llvm::GlobalVariable>(Base) ||
      llvm::isa<llvm::AllocaInst>(Base)) {
    // If Base is an AllocaInst that is a debug-info parameter slot, try to
    // recover the underlying stored value (which may be a function argument
    // or a global). This handles the case where traceThroughDebugSlot did
    // not fire because V was not a load (e.g. the lock operand is the
    // alloca itself, or V was a bitcast whose stripping landed on the
    // alloca rather than on a load of the alloca).
    if (auto *AI = llvm::dyn_cast<llvm::AllocaInst>(Base)) {
      const llvm::Value *StoredValue = nullptr;
      int StoreCount = 0;
      bool Conflicting = false;
      for (auto *User : AI->users()) {
        auto *SI = llvm::dyn_cast<llvm::StoreInst>(User);
        if (!SI) continue;
        if (SI->getPointerOperand() != AI) continue;
        StoreCount++;
        const llvm::Value *SV = SI->getValueOperand();
        if (auto *LoadSV = llvm::dyn_cast<llvm::LoadInst>(SV)) {
          if (auto *LoadPtr = LoadSV->getPointerOperand()) {
            const llvm::Value *LoadPtrStripped = LoadPtr;
            while (LoadPtrStripped) {
              if (auto *BC = llvm::dyn_cast<llvm::BitCastOperator>(LoadPtrStripped)) {
                LoadPtrStripped = BC->getOperand(0);
                continue;
              }
              if (auto *GEP = llvm::dyn_cast<llvm::GEPOperator>(LoadPtrStripped)) {
                LoadPtrStripped = GEP->getPointerOperand();
                continue;
              }
              break;
            }
            if (LoadPtrStripped == AI) continue;
          }
        }
        if (StoredValue && SV != StoredValue) {
          Conflicting = true;
          break;
        }
        StoredValue = SV;
      }
      if (!Conflicting && StoreCount > 0 && StoredValue) {
        // Recursively resolve the stored value in F's context.
        return resolveLockSourceInFunction(StoredValue, F);
      }
    }
    return {-1, Base};
  }

  // Untraceable (load, function arg of a different function, etc.)
  return {-1, nullptr};
}

// Classify a call using the precomputed lock-effects. If the callee has known
// effects, returns a non-None Op and populates EffectsOut (when non-null) with
// the resolved effects in the caller's context.
ConcurrencyCallInfo LocksetAnalysis::classifyWrapperCall(
    const llvm::CallBase *CB,
    std::vector<LockEffect> *EffectsOut) const {
  ConcurrencyCallInfo Info;  // Op = None by default
  if (!CB) return Info;

  const auto *Callee = CB->getCalledFunction();
  if (!Callee) {
    if (CB->isIndirectCall()) {
      if (const auto *Fptr = CB->getCalledOperand()) {
        if (const auto *F2 = llvm::dyn_cast<llvm::Function>(Fptr)) {
          Callee = F2;
        } else if (const auto *GA =
                       llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
          Callee = llvm::dyn_cast<llvm::Function>(GA->getAliasee());
        }
      }
    }
  }
  if (!Callee) return Info;

  auto It = FunctionLockEffects.find(Callee);
  if (It == FunctionLockEffects.end()) return Info;

  const auto *Caller = CB->getParent()->getParent();
  bool AnyResolved = false;

  for (const auto &E : It->second) {
    LockEffect NE;
    NE.Op = E.Op;
    NE.Kind = E.Kind;

    if (E.ArgIndex >= 0) {
      if (CB->arg_size() <= (unsigned)E.ArgIndex) continue;
      const auto *ActVal = CB->getArgOperand(E.ArgIndex);
      if (!ActVal) continue;
      auto [AIdx, Src] = resolveLockSourceInFunction(ActVal, Caller);
      NE.ArgIndex = AIdx;
      NE.Source = Src;
    } else {
      NE.ArgIndex = -1;
      NE.Source = E.Source;
    }

    if (EffectsOut) EffectsOut->push_back(NE);
    AnyResolved = true;
  }

  if (AnyResolved) {
    Info.Op = ConcurrencyOp::Lock;
  }
  return Info;
}

void LocksetAnalysis::analyzeFunction(const llvm::Function *F) {
  if (!F || F->isDeclaration()) return;

  FunctionLocksetSummary Summary;

  const auto &EntryBlock = F->getEntryBlock();

  std::queue<const llvm::BasicBlock *> Worklist;
  std::set<const llvm::BasicBlock *> InWorklist;
  Worklist.push(&EntryBlock);
  InWorklist.insert(&EntryBlock);

  BlockState EntryState;
  BlockStates[&EntryBlock] = EntryState;

  LockSet FunctionEntryLocks;

  unsigned MaxIterations = 100000;
  unsigned Iterations = 0;

  while (!Worklist.empty() && Iterations < MaxIterations) {
    ++Iterations;
    const auto *BB = Worklist.front();
    Worklist.pop();
    InWorklist.erase(BB);

    auto &State = BlockStates[BB];

    // === Merge predecessor locksets (must-set intersection) ===
    LockSet EntryLocks;
    if (!State.PredLocks.empty()) {
      bool First = true;
      for (const auto &[Pred, Locks] : State.PredLocks) {
        (void)Pred;
        if (First) {
          EntryLocks = Locks;
          First = false;
        } else {
          EntryLocks = intersectLockSets(EntryLocks, Locks);
        }
      }
    }
    // === Merge predecessor released sets (union: a lock released along ANY
    // incoming path counts as potentially released before this block).
    // This is conservative but safe for edge pruning. ===
    LockSet EntryReleased;
    for (const auto &[Pred, RelSet] : State.PredReleased) {
      (void)Pred;
      EntryReleased = unionLockSets(EntryReleased, RelSet);
    }

    LockSet CurrentLocks = EntryLocks;
    LockSet CurrentReleased = EntryReleased;

    for (const auto &I : *BB) {
      // Extract the call base once; every path that consults LockArgIndex,
      // CondArgIndex, ThreadArgIndex etc. only runs when this is non-null.
      // Declared outside the inner if-block so the dispatch branches below
      // (WrapperEffects loop, primitive-path branches) can use it to call
      // getArgOperand() safely.
      const auto *CB_I = llvm::dyn_cast<llvm::CallBase>(&I);

      ConcurrencyCallInfo CallInfo;

      // Wrapper effects resolved at the call site (populated only when the
      // callee has a non-empty lock-effect summary and is not itself a
      // primitive lock function).
      std::vector<LockEffect> WrapperEffects;

      if (CB_I) {
        const auto *Callee = CB_I->getCalledFunction();
        if (Callee) {
          CallInfo = ConcurrencyModel::getInstance().classifyCall(Callee);
        } else if (CB_I->isIndirectCall()) {
          const auto *Fptr = CB_I->getCalledOperand();
          if (Fptr) {
            if (const auto *F2 = llvm::dyn_cast<llvm::Function>(Fptr)) {
              CallInfo = ConcurrencyModel::getInstance().classifyCall(F2);
            } else if (const auto *GA =
                           llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
              if (const auto *Aliasee = llvm::dyn_cast<llvm::Function>(
                      GA->getAliasee())) {
                CallInfo = ConcurrencyModel::getInstance().classifyCall(Aliasee);
              }
            }
          }
        }

        // If the standard model didn't classify this call, check whether the
        // callee is a known wrapper (has a non-empty lock-effect summary).
        if (CallInfo.Op == ConcurrencyOp::None) {
          CallInfo = classifyWrapperCall(CB_I, &WrapperEffects);
        }
      }

      State.InstLocks[&I] = CurrentLocks;
      State.InstReleased[&I] = CurrentReleased;
      // Peahen-style: store per-function instruction-to-lockset mapping
      FunctionInstLocks[F][&I] = CurrentLocks;
      FunctionInstReleased[F][&I] = CurrentReleased;

      if (CallInfo.Op == ConcurrencyOp::Lock ||
          CallInfo.Op == ConcurrencyOp::ReadLock ||
          CallInfo.Op == ConcurrencyOp::WriteLock ||
          CallInfo.Op == ConcurrencyOp::TimedLock) {

        // Wrapper call path: the call's actual "lock argument" is determined
        // by the effect's ArgIndex / Source, not by the primitive's
        // LockArgIndex. If WrapperEffects is non-empty, iterate the effects;
        // otherwise fall back to the primitive-argument path.
        if (!WrapperEffects.empty()) {
          for (const auto &E : WrapperEffects) {
            // Skip unlock effects (handled in unlock branch below).
            if (E.Op == ConcurrencyOp::Unlock) continue;
            // Resolve the lock operand based on E's source.
            const llvm::Value *LockArg = nullptr;
            if (E.ArgIndex >= 0 && CB_I &&
                CB_I->arg_size() > (unsigned)E.ArgIndex) {
              LockArg = CB_I->getArgOperand(E.ArgIndex);
            } else if (E.Source) {
              LockArg = E.Source;
            }
            if (!LockArg) continue;

            LockInfo LI = resolveLockInfo(LockArg, &I, E.Kind);

            // Build the effective held-set for edge creation: only include
            // locks that were NOT released on any path up to here.
            LockSet EffectiveHeld;
            for (const auto &H : CurrentLocks) {
              if (!lockSetContains(CurrentReleased, H))
                EffectiveHeld.push_back(H);
            }

            // Create lock-graph edge from (effectively) held locks to this lock.
            updateLockGraphContext(EffectiveHeld, {LI}, &I, F);

            // ConditionWait: add to lockset (with ConditionVar kind) so
            // that a subsequent cond_signal(C2) creates the edge C1->C2.
            // ConditionSignal/Broadcast: create edge only, do NOT add.
            // Regular locks: add to lockset.
            if (E.Op == ConcurrencyOp::ConditionWait) {
              CurrentLocks = unionLockSets(CurrentLocks, {LI});
              // Reacquiring after wait means the mutex isn't "released"
              // anymore along this path.
              if (CB_I && CB_I->arg_size() > CallInfo.CondLockArgIndex) {
                const auto *MxArg = CB_I->getArgOperand(CallInfo.CondLockArgIndex);
                LockInfo MLI = resolveLockInfo(MxArg, &I, LockKind::Blocking);
                CurrentReleased = removeFromLockSet(CurrentReleased, MLI);
              }
              Summary.LockActions.push_back({true, LI, &I});
            } else if (E.Op != ConcurrencyOp::ConditionSignal &&
                       E.Op != ConcurrencyOp::ConditionBroadcast) {
              CurrentLocks = unionLockSets(CurrentLocks, {LI});
              // Re-acquire: remove LI from the released set so that any
              // *subsequent* lock within this function correctly treats LI
              // as "currently held" when constructing edges. Without this,
              // a lock that was released once would be excluded from every
              // later effective-held set, missing cross-cycle edges of the
              // pattern L(A)->L(B)->U(A)->U(B) ... L(B)->L(A).
              CurrentReleased = removeFromLockSet(CurrentReleased, LI);
              Summary.LockActions.push_back({true, LI, &I});
            }
          }
        } else if (CB_I && CB_I->arg_size() > CallInfo.LockArgIndex) {
          const auto *LockArg = CB_I->getArgOperand(CallInfo.LockArgIndex);
          LockKind LK = LockKind::Blocking;
          if (CallInfo.Op == ConcurrencyOp::ReadLock) LK = LockKind::ReadLock;
          if (CallInfo.Op == ConcurrencyOp::WriteLock) LK = LockKind::WriteLock;
          LockInfo LI = resolveLockInfo(LockArg, &I, LK);

          // Only create edges from held locks NOT released before here.
          LockSet EffectiveHeld;
          for (const auto &H : CurrentLocks) {
            if (!lockSetContains(CurrentReleased, H))
              EffectiveHeld.push_back(H);
          }

          updateLockGraphContext(EffectiveHeld, {LI}, &I, F);
          CurrentLocks = unionLockSets(CurrentLocks, {LI});
          CurrentReleased = removeFromLockSet(CurrentReleased, LI);
          Summary.LockActions.push_back({true, LI, &I});
        }
      } else if (CallInfo.Op == ConcurrencyOp::TryLock ||
                 CallInfo.Op == ConcurrencyOp::TryReadLock ||
                 CallInfo.Op == ConcurrencyOp::TryWriteLock) {
        if (CB_I && CB_I->arg_size() > CallInfo.LockArgIndex) {
          const auto *LockArg = CB_I->getArgOperand(CallInfo.LockArgIndex);
          LockInfo LI = resolveLockInfo(LockArg, &I, LockKind::NonBlocking);

          LockSet EffectiveHeld;
          for (const auto &H : CurrentLocks) {
            if (!lockSetContains(CurrentReleased, H))
              EffectiveHeld.push_back(H);
          }

          // try_lock: create edge only from the definitely-held (must) set.
          // We conservatively add LI to CurrentLocks (may-set semantics).
          updateLockGraphContext(EffectiveHeld, {LI}, &I, F);
          CurrentLocks = unionLockSets(CurrentLocks, {LI});
          CurrentReleased = removeFromLockSet(CurrentReleased, LI);
          Summary.LockActions.push_back({true, LI, &I});
        }
      } else if (CallInfo.Op == ConcurrencyOp::Unlock) {
        // Wrapper call path: an Unlock effect inside a wrapper call.
        if (!WrapperEffects.empty()) {
          for (const auto &E : WrapperEffects) {
            if (E.Op != ConcurrencyOp::Unlock) continue;
            const llvm::Value *LockArg = nullptr;
            if (E.ArgIndex >= 0 && CB_I &&
                CB_I->arg_size() > (unsigned)E.ArgIndex) {
              LockArg = CB_I->getArgOperand(E.ArgIndex);
            } else if (E.Source) {
              LockArg = E.Source;
            }
            if (!LockArg) continue;

            LockInfo LI = resolveLockInfo(LockArg, &I, LockKind::Blocking);
            Summary.LockActions.push_back({false, LI, &I});
            CurrentLocks = removeFromLockSet(CurrentLocks, LI);
            // Frama-C style: track that LI was released so it no longer
            // forms edges with subsequent locks on the same path.
            CurrentReleased = unionLockSets(CurrentReleased, {LI});
          }
        } else if (CB_I && CB_I->arg_size() > CallInfo.LockArgIndex) {
          const auto *LockArg = CB_I->getArgOperand(CallInfo.LockArgIndex);
          LockInfo LI = resolveLockInfo(LockArg, &I, LockKind::Blocking);

          Summary.LockActions.push_back({false, LI, &I});
          CurrentLocks = removeFromLockSet(CurrentLocks, LI);
          // Track release for future-edge pruning.
          CurrentReleased = unionLockSets(CurrentReleased, {LI});
        }
        // Purge all condition variables from the lockset at any unlock.
        {
          LockSet Purged;
          for (const auto &L : CurrentLocks) {
            if (!L.isConditionVar())
              Purged.push_back(L);
          }
          CurrentLocks = std::move(Purged);
        }
      } else if (CallInfo.Op == ConcurrencyOp::ThreadCreate) {
        if (CB_I && CB_I->arg_size() > CallInfo.EntryPointArgIndex) {
          const auto *EntryPointArg = CB_I->getArgOperand(
              CallInfo.EntryPointArgIndex);
          if (const auto *ThreadFn =
                  llvm::dyn_cast<llvm::Function>(EntryPointArg)) {
            if (!ThreadFn->isDeclaration()) {
              auto ThreadSummaryIt = FunctionSummaries.find(ThreadFn);
              if (ThreadSummaryIt != FunctionSummaries.end()) {
                const auto &ThreadSummary = ThreadSummaryIt->second;
                for (const auto &ExitState : ThreadSummary.ExitStates) {
                  CurrentLocks = unionLockSets(CurrentLocks,
                                               ExitState.HeldLocks);
                }
              }
            }
          }
        }
      } else if (CallInfo.Op == ConcurrencyOp::ConditionWait) {
        // pthread_cond_wait(cond, mutex):
        //   Atomically release mutex + wait on cond. On wakeup re-acquire mutex.
        // Model: mutex is temporarily released (add to Released so it does
        // NOT form an edge with cond), then re-assert the mutex held on
        // wakeup. Condition variables are NOT added to the lockset and
        // NOT modelled as lock graph nodes — they are synchronization
        // primitives, not locks, and cannot participate in deadlock cycles.
        LockInfo MutexLI;
        bool HasMutex = false;
        if (CB_I && CB_I->arg_size() > CallInfo.CondLockArgIndex) {
          const auto *MxArg = CB_I->getArgOperand(CallInfo.CondLockArgIndex);
          MutexLI = resolveLockInfo(MxArg, &I, LockKind::Blocking);
          HasMutex = true;
          // Temporarily drop the mutex so the edge Held(mutex)->cond is
          // NOT built (mutex is released before wait).
          CurrentLocks = removeFromLockSet(CurrentLocks, MutexLI);
          CurrentReleased = unionLockSets(CurrentReleased, {MutexLI});
        }
        // Re-acquire the mutex after wait (model the return path).
        if (HasMutex) {
          CurrentLocks = unionLockSets(CurrentLocks, {MutexLI});
          CurrentReleased = removeFromLockSet(CurrentReleased, MutexLI);
        }
      } else if (CallInfo.Op == ConcurrencyOp::ConditionSignal ||
                 CallInfo.Op == ConcurrencyOp::ConditionBroadcast) {
        // Condition signal/broadcast: no lock graph edges. Condition
        // variables are not locks and do not participate in deadlock cycles.
      } else if (llvm::isa<llvm::CallBase>(&I) &&
                 CallInfo.Op == ConcurrencyOp::None) {
        if (const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I)) {
          const auto *Callee = CB->getCalledFunction();
          if (Callee && !Callee->isDeclaration()) {
            auto CalleeSummaryIt = FunctionSummaries.find(Callee);
            if (CalleeSummaryIt != FunctionSummaries.end()) {
              const auto &CalleeSummary = CalleeSummaryIt->second;

              // === Cross-function summary instantiation ===
              // Build a mapping: callee-argument-slot -> caller-context
              // LockInfo. This is needed to correctly re-resolve locks
              // that were described relative to the callee's arguments.
              std::vector<LockInfo> ArgMap(CB->arg_size());
              for (unsigned Ai = 0; Ai < CB->arg_size(); ++Ai) {
                ArgMap[Ai] = resolveLockInfo(CB->getArgOperand(Ai), &I,
                                             LockKind::Blocking);
              }

              LockSet CombinedLocks = CurrentLocks;
              LockSet CombinedReleased = CurrentReleased;
              for (const auto &ExitState : CalleeSummary.ExitStates) {
                // Translate callee-relative lock infos to caller context.
                // For each lock in ExitState: if Base is a callee argument,
                // replace with ArgMap[argno]. Otherwise keep as-is (global/
                // local allocation).
                auto translateLock = [&](const LockInfo &L) -> LockInfo {
                  if (!L.Base) return L;
                  // Check: is L.Base one of Callee's formal arguments?
                  unsigned ArgNo = 0;
                  for (const auto &A : Callee->args()) {
                    if (&A == L.Base) {
                      if (ArgNo < ArgMap.size()) {
                        LockInfo R = ArgMap[ArgNo];
                        R.Offset += L.Offset;
                        R.Kind = L.Kind;
                        if (!R.SourceInst) R.SourceInst = L.SourceInst;
                        return R;
                      }
                      break;
                    }
                    ++ArgNo;
                  }
                  return L;
                };
                for (const auto &L : ExitState.HeldLocks) {
                  CombinedLocks = unionLockSets(CombinedLocks,
                                                {translateLock(L)});
                }
                for (const auto &L : ExitState.ReleasedLocks) {
                  CombinedReleased = unionLockSets(CombinedReleased,
                                                   {translateLock(L)});
                }
              }
              CurrentLocks = CombinedLocks;
              CurrentReleased = CombinedReleased;
            }
          }
        }
      }
    }

    State.ExitLock = CurrentLocks;
    State.ExitReleased = CurrentReleased;

    for (const auto *Succ : successors(BB)) {
      auto &SuccState = BlockStates[Succ];
      SuccState.PredLocks[BB] = CurrentLocks;
      SuccState.PredReleased[BB] = CurrentReleased;

      if (!InWorklist.count(Succ)) {
        Worklist.push(Succ);
        InWorklist.insert(Succ);
      }
    }
  }

  Summary.ExitStates.push_back(LocksetState(FunctionEntryLocks, ""));
  for (const auto &[B, State] : BlockStates) {
    if (B->getTerminator()->getNumSuccessors() == 0) {
      Summary.ExitStates.push_back(
          LocksetState(State.ExitLock, State.ExitReleased, ""));
    }
  }

  FunctionSummaries[F] = Summary;

  BlockStates.clear();
}

void LocksetAnalysis::updateLockGraph(const LockSet &HeldLocks,
                                       const LockSet &NewLocks,
                                       const llvm::Instruction *I) {
  for (const auto &Held : HeldLocks) {
    for (const auto &NewLock : NewLocks) {
      if (!(Held == NewLock)) {
        LG.addEdge(Held, NewLock, I);
      }
    }
  }
}

void LocksetAnalysis::updateLockGraphContext(const LockSet &HeldLocks,
                                             const LockSet &NewLocks,
                                             const llvm::Instruction *LockInst,
                                             const llvm::Function *F) {
  unsigned TID = getThreadIDForFunction(F);

  for (const auto &Held : HeldLocks) {
    for (const auto &NewLock : NewLocks) {
      if (!(Held == NewLock)) {
        // Skip edges involving condition variables. Condition variables
        // are not locks and cannot participate in deadlock cycles:
        // pthread_cond_wait atomically releases the mutex and blocks, so
        // it neither holds nor waits in the lock-graph sense.
        if (Held.isConditionVar() || NewLock.isConditionVar())
          continue;

        // Find the source instruction where Held was acquired
        const llvm::Instruction *SrcInst = Held.SourceInst;

        // Use Peahen-style context-aware edge
        LG.addContextEdge(Held, NewLock, SrcInst, LockInst, TID, F);
      }
    }
  }
}

LockSet LocksetAnalysis::getHeldLocksAt(const llvm::Instruction *I) const {
  if (!I) return {};

  const auto *BB = I->getParent();
  auto It = BlockStates.find(BB);
  if (It == BlockStates.end()) return {};

  const auto &State = It->second;
  auto It2 = State.InstLocks.find(I);
  if (It2 != State.InstLocks.end()) {
    return It2->second;
  }

  return {};
}

LockSet LocksetAnalysis::getHeldLocksInFunction(const llvm::Function *F,
                                                  const llvm::Instruction *I) const {
  if (!F || !I) return {};

  auto FuncIt = FunctionInstLocks.find(F);
  if (FuncIt == FunctionInstLocks.end()) return {};

  auto InstIt = FuncIt->second.find(I);
  if (InstIt != FuncIt->second.end()) {
    return InstIt->second;
  }

  return {};
}

bool LocksetAnalysis::isLockHeldWhen(const LockInfo &Held,
                                      const LockInfo &Acquiring,
                                      const llvm::Instruction *AcquireInst) const {
  if (!AcquireInst) return false;

  const auto *BB = AcquireInst->getParent();
  if (!BB) return false;
  const auto *F = BB->getParent();
  if (!F) return false;

  LockSet HeldLocks = getHeldLocksInFunction(F, AcquireInst);

  for (const auto &L : HeldLocks) {
    if (L == Held) return true;
  }

  return false;
}

unsigned LocksetAnalysis::getThreadIDForFunction(const llvm::Function *F) const {
  if (!F) return 0;
  auto It = ThreadMapping.find(F);
  if (It != ThreadMapping.end()) {
    return It->second;
  }
  return 0;
}

bool LocksetAnalysis::hasLockAt(const llvm::Instruction *I,
                                 const LockInfo &Lock) const {
  LockSet Locks = getHeldLocksAt(I);
  return lockSetContains(Locks, Lock);
}

LockSet LocksetAnalysis::analyzeBlock(const llvm::BasicBlock *BB,
                                       const LockSet &EntryLocks,
                                       const llvm::Function *F) {
  return EntryLocks;
}

LockSet LocksetAnalysis::processInstruction(const llvm::Instruction *I,
                                              const LockSet &CurrentLocks,
                                              const llvm::Function *F) {
  return CurrentLocks;
}

LockSet LocksetAnalysis::getLockOperand(const llvm::Value *V,
                                        const llvm::Instruction *I) const {
  if (!V) return {};
  LockInfo LI = resolveLockInfo(V, I, LockKind::Blocking);
  return {LI};
}

LockSet LocksetAnalysis::resolveLockValue(const llvm::Value *V,
                                            const llvm::Instruction *I) const {
  if (!V) return {};
  LockInfo LI = resolveLockInfo(V, I, LockKind::Blocking);
  return {LI};
}

// =============================================================================
// === Optimization: proper pointer analysis for lock identity ================
// =============================================================================
//
// The previous resolveLockValue was a no-op: it used the raw Value* as the
// lock base. This caused severe imprecision:
//   - pthread_mutex_lock(&mutex) passes a bitcast/GEP ConstantExpr of the
//     global @mutex, not the GlobalVariable itself. The raw Value* is the
//     ConstantExpr, so two different bitcast expressions of the same global
//     would be treated as different locks.
//   - Struct field accesses via GetElementPtrInst (e.g. &obj->lock_field)
//     would use the GEP instruction as the lock base, not the underlying
//     allocation.
//
// The new implementation traces through GEP, bitcast, and ConstantExpr to
// find the underlying allocation (GlobalVariable or AllocaInst) and computes
// the byte offset. This gives precise lock identity.
//
// This is a simplified Steensgaard-style flow-insensitive points-to analysis
// sufficient for the lock-identity use case. It handles:
//   1. GlobalVariable -> base allocation, offset 0
//   2. AllocaInst -> base allocation, offset 0
//   3. GetElementPtrInst / GEPOperator -> trace pointer operand, accumulate
//      offset using the DataLayout
//   4. BitCastInst / BitCastOperator -> trace through to the operand
//   5. ConstantExpr -> decompose (may contain GEP, bitcast, etc.)
//   6. LoadInst -> trace through to its pointer operand if that operand
//      refers to a global or local allocation. This handles the common case
//      of a global pointer variable that stores a heap-allocated mutex:
//      e.g. `void *doneMutex; ... pthread_mutex_lock(doneMutex);` where
//      `doneMutex` is loaded before being passed. Different load sites of
//      the same global pointer should refer to the same lock.
//   7. Function argument -> use as-is (context-insensitive)
//   8. AddrSpaceCastOperator -> trace through
// =============================================================================

std::pair<const llvm::Value *, int64_t>
LocksetAnalysis::getBaseAndOffset(const llvm::Value *V) const {
  if (!V) return {nullptr, 0};

  int64_t Offset = 0;

  // Guard against infinite loops from pathological IR (constant expr cycles).
  unsigned StripBudget = 64;

  // Iteratively strip pointer-adjusting operations until we reach a base
  // allocation (GlobalVariable, AllocaInst) or an untraceable value.
  while (V && StripBudget--) {
    // 1. GlobalVariable: this is a base allocation.
    if (llvm::isa<llvm::GlobalVariable>(V)) {
      return {V, Offset};
    }

    // 2. AllocaInst: this is a base allocation (stack memory).
    if (llvm::isa<llvm::AllocaInst>(V)) {
      return {V, Offset};
    }

    // 3. GetElementPtrInst or GEPOperator (includes ConstantExpr GEP):
    //    accumulate the offset and continue with the pointer operand.
    if (auto *GEP = llvm::dyn_cast<llvm::GEPOperator>(V)) {
      const llvm::DataLayout &DL = Mod.getDataLayout();
      llvm::APInt GEOPOffset(DL.getPointerTypeSizeInBits(V->getType()), 0);
      if (GEP->accumulateConstantOffset(DL, GEOPOffset)) {
        Offset += GEOPOffset.getSExtValue();
      }
      V = GEP->getPointerOperand();
      continue;
    }

    // 4. BitCastInst or BitCastOperator: look through to the operand.
    if (auto *BC = llvm::dyn_cast<llvm::BitCastOperator>(V)) {
      V = BC->getOperand(0);
      continue;
    }

    // 5. AddrSpaceCastOperator: look through.
    if (auto *ASC = llvm::dyn_cast<llvm::AddrSpaceCastOperator>(V)) {
      V = ASC->getOperand(0);
      continue;
    }

    // 6. ConstantExpr: if it's an inttoptr, try to look at the integer
    //    source. Otherwise stop.
    if (auto *CE = llvm::dyn_cast<llvm::ConstantExpr>(V)) {
      if (CE->getOpcode() == llvm::Instruction::IntToPtr) {
        V = CE->getOperand(0);
        continue;
      }
      if (CE->getOpcode() == llvm::Instruction::PtrToInt) {
        V = CE->getOperand(0);
        continue;
      }
      // GEPOp / BitCastOperator should have handled other cases. Stop.
      break;
    }

    // 7. SelectInst: both operands may refer to the same lock under
    //    different conditions. If both sides resolve to the *same* base
    //    (common when a function selects between two equivalent lock
    //    pointers), use that base. Otherwise fall back to the Select as
    //    the identity (conservative: imprecise but no false negatives).
    if (auto *SI = llvm::dyn_cast<llvm::SelectInst>(V)) {
      auto [TBase, TOff] = getBaseAndOffset(SI->getTrueValue());
      auto [FBase, FOff] = getBaseAndOffset(SI->getFalseValue());
      if (TBase && FBase && TBase == FBase && TOff == FOff) {
        return {TBase, Offset + TOff};
      }
      // Conservatively use the select itself.
      return {V, Offset};
    }

    // 8. PHINode: similar to SelectInst - if all incoming values resolve
    //    to the same base + offset, use it. Otherwise fall back to PHI.
    if (auto *PHI = llvm::dyn_cast<llvm::PHINode>(V)) {
      bool AllSame = true;
      const llvm::Value *FirstBase = nullptr;
      int64_t FirstOff = 0;
      bool FirstSet = false;
      for (unsigned i = 0; i < PHI->getNumIncomingValues(); ++i) {
        auto [B, O] = getBaseAndOffset(PHI->getIncomingValue(i));
        if (!B) { AllSame = false; break; }
        if (!FirstSet) {
          FirstBase = B; FirstOff = O; FirstSet = true;
        } else if (B != FirstBase || O != FirstOff) {
          AllSame = false; break;
        }
      }
      if (AllSame && FirstSet) {
        return {FirstBase, Offset + FirstOff};
      }
      return {V, Offset};
    }

    // 9. LoadInst: dynamically loaded pointer. Try to trace through to the
    //    pointer operand. If the pointer operand is a GlobalVariable or
    //    AllocaInst (a global/local pointer slot that stores a mutex), then
    //    the lock identity is that pointer slot. Also try ONE level of
    //    indirect load: if the load's pointer operand is itself a load
    //    from a slot (e.g. a struct containing a pointer-to-mutex), we
    //    still want to unify.
    if (auto *LI = llvm::dyn_cast<llvm::LoadInst>(V)) {
      const llvm::Value *PtrOp = LI->getPointerOperand();
      if (PtrOp) {
        // Strip GEP/bitcast on the pointer operand to find the underlying
        // storage location.
        auto [PtrBase, PtrOff] = getBaseAndOffset(PtrOp);
        if (PtrBase && (llvm::isa<llvm::GlobalVariable>(PtrBase) ||
                        llvm::isa<llvm::AllocaInst>(PtrBase))) {
          // The lock is stored in a global/local pointer slot. Use that
          // slot as the lock identity, with the offset of the slot.
          return {PtrBase, Offset + PtrOff};
        }
        // Also try: if PtrOp itself is a LoadInst from a base slot, use
        // the original slot (1-level indirection, chain of two loads).
        if (auto *OuterLoad = llvm::dyn_cast<llvm::LoadInst>(PtrOp)) {
          auto [OuterBase, OuterOff] =
              getBaseAndOffset(OuterLoad->getPointerOperand());
          if (OuterBase && (llvm::isa<llvm::GlobalVariable>(OuterBase) ||
                            llvm::isa<llvm::AllocaInst>(OuterBase))) {
            return {OuterBase, Offset + OuterOff};
          }
        }
      }
      // Couldn't trace to a global/local slot; use the load itself.
      return {V, Offset};
    }

    // 10. Function argument, or any other value: use as-is.
    break;
  }

  return {V, Offset};
}

LockInfo LocksetAnalysis::resolveLockInfo(const llvm::Value *V,
                                          const llvm::Instruction *I,
                                          LockKind Kind) const {
  if (!V) {
    return LockInfo(nullptr, 0, Kind, I);
  }

  auto [Base, Offset] = getBaseAndOffset(V);

  // If tracing produced a null base, fall back to the original value to
  // avoid losing the lock entirely (better an imprecise lock than no lock).
  if (!Base) Base = V;

  return LockInfo(Base, Offset, Kind, I);
}

} // namespace deadlock
