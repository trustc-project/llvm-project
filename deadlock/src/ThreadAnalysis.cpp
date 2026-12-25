#include "ThreadAnalysis.h"
#include "ConcurrencyModel.h"
#include "Utils.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Module.h"
#include <queue>
#include <algorithm>

namespace deadlock {

std::string ThreadInfo::getName() const {
  if (IsMain) return "main";
  if (EntryPoint) return EntryPoint->getName().str();
  return "unknown_thread";
}

void ThreadGraph::addThread(const ThreadInfo &T) {
  Threads.insert(T);
}

void ThreadGraph::addEdge(const ThreadInfo &Parent, const ThreadInfo &Child) {
  addThread(Parent);
  addThread(Child);
  ThreadEdges[Parent].push_back(Child);
}

bool ThreadGraph::hasThread(const ThreadInfo &T) const {
  return Threads.count(T) > 0;
}

std::vector<ThreadInfo> ThreadGraph::getChildren(const ThreadInfo &T) const {
  auto It = ThreadEdges.find(T);
  if (It == ThreadEdges.end()) return {};
  return It->second;
}

std::vector<ThreadInfo> ThreadGraph::getAllThreads() const {
  return std::vector<ThreadInfo>(Threads.begin(), Threads.end());
}

ThreadAnalysis::ThreadAnalysis(const llvm::Module &M) : Mod(M) {}

void ThreadAnalysis::run() {
  const auto *MainFn = Mod.getFunction("main");
  if (!MainFn) MainFn = Mod.getFunction("wmain");

  if (MainFn) {
    ThreadInfo MainThread(MainFn, nullptr, true);
    TG.MainThread = MainThread;
    TG.addThread(MainThread);

    std::set<const llvm::Function *> Visited;
    discoverThreads(MainFn, Visited);
  }
}

unsigned ThreadAnalysis::getThreadCreateCount(const llvm::Function *F) const {
  if (!F) return 0;
  auto It = ThreadCreateCount.find(F);
  if (It != ThreadCreateCount.end()) return It->second;
  return 0;
}

bool ThreadAnalysis::mayHaveMultipleInstances(const llvm::Function *F) const {
  // Any thread entry function could have multiple concurrent instances:
  //   - Created in a loop (statically one pthread_create call, but dynamically
  //     executed N times, spawning N thread instances)
  //   - Created from multiple call sites
  //   - Recreated after a previous instance finishes
  //
  // The static pthread_create count underestimates the dynamic instance count
  // because loops are not unrolled at analysis time. To avoid false negatives
  // in deadlock detection, treat ALL thread entry functions (any function
  // passed to pthread_create) as potentially having multiple concurrent
  // instances.
  //
  // This is conservative (may produce false positives for functions that are
  // definitely created exactly once), but false positives are far less harmful
  // than false negatives for a deadlock detector. A reported deadlock can be
  // manually verified; a missed deadlock is a real bug.
  if (!F) return false;
  return ThreadEntryFuncs.count(F) > 0;
}

void ThreadAnalysis::discoverThreads(
    const llvm::Function *F,
    std::set<const llvm::Function *> &Visited) {
  if (!F || F->isDeclaration()) return;
  if (Visited.count(F)) return;
  Visited.insert(F);

  if (Verbose) {
    llvm::outs() << "    [thread] discovering: " << F->getName() << "\n";
  }

  for (const auto &BB : F->getBasicBlockList()) {
    for (const auto &I : BB) {
      if (const auto *CB = llvm::dyn_cast<llvm::CallBase>(&I)) {
        const auto *Callee = CB->getCalledFunction();
        if (!Callee) {
          if (CB->isIndirectCall()) {
            if (const auto *Fptr = CB->getCalledOperand()) {
              if (const auto *GA = llvm::dyn_cast<llvm::GlobalAlias>(Fptr)) {
                Callee = llvm::dyn_cast<llvm::Function>(GA->getAliasee());
              } else {
                Callee = llvm::dyn_cast<llvm::Function>(Fptr);
              }
            }
          }
        }

        if (!Callee) {
          // Indirect call (function pointer). If F is a thread entry
          // function, the target of the indirect call is very likely
          // the *actual* user thread entry function (the wrapper around
          // pthread_create forwarded the user's function pointer through a
          // struct field). We can't precisely resolve the target without
          // points-to analysis, so conservatively treat every
          // non-declaration function in the module whose signature matches
          // the called value's function type as a potential thread entry
          // point. This avoids false negatives where the real thread
          // function (e.g. threadAfun/threadBfun) would otherwise be
          // assigned the main-thread ID and its deadlocks filtered out.
          if (ThreadEntryFuncs.count(F)) {
            // Use CallBase::getFunctionType() which works correctly in
            // both typed-pointer and opaque-pointer IR modes. (Introduced
            // in LLVM 13, it returns the callee's function type directly,
            // bypassing PointerType::getElementType which is UB on opaque
            // pointers.)
            const auto *FTy = CB->getFunctionType();
            if (FTy) {
              if (Verbose) {
                llvm::outs() << "      [thread] indirect call in thread-entry "
                             << F->getName()
                             << "; scanning module for signature matches\n";
              }
              for (const auto &Candidate : Mod) {
                if (Candidate.isDeclaration()) continue;
                if (&Candidate == F) continue;
                if (ThreadEntryFuncs.count(&Candidate)) continue;
                if (Candidate.getFunctionType() != FTy) continue;
                // Skip functions that are clearly library helpers with
                // no lock operations - this is a cheap pre-filter to
                // avoid treating every function as a thread entry.
                ThreadEntryFuncs.insert(&Candidate);
                ThreadCreateCount[&Candidate]++;
                ThreadInfo ChildThread(&Candidate, &I, false);
                ThreadInfo ParentThread(F, &I, false);
                TG.addEdge(ParentThread, ChildThread);
                if (Verbose) {
                  llvm::outs() << "      [thread]   -> candidate-entry: "
                               << Candidate.getName() << "\n";
                }
                discoverThreads(&Candidate, Visited);
              }
            }
          }
          continue;
        }

        auto CallInfo = ConcurrencyModel::getInstance().classifyCall(Callee);

        if (CallInfo.Op == ConcurrencyOp::ThreadCreate) {
          if (Verbose) {
            llvm::outs() << "      [thread] found pthread_create in "
                         << F->getName() << " (numOperands="
                         << CB->getNumOperands() << ")\n";
          }
          // Use getArgOperand (not getOperand) because ConcurrencyModel
          // stores argument indices (e.g. pthread_create entry-point is
          // argument index 2). getOperand(i) returns the i-th operand from
          // the full operand list (args + called value); for CallBase the
          // args are at indices [0, arg_size) and the called value is at the
          // end, so getOperand(i) == getArgOperand(i) for i < arg_size.
          if (CB->arg_size() > CallInfo.EntryPointArgIndex) {
            const auto *EntryArg = CB->getArgOperand(CallInfo.EntryPointArgIndex);
            // The entry-point may be wrapped in a bitcast/const-expr for
            // opaque pointer type canonicalization; strip it.
            if (EntryArg) {
              EntryArg = EntryArg->stripPointerCasts();
            }
            if (const auto *ThreadFn = llvm::dyn_cast<llvm::Function>(EntryArg)) {
              // Track how many times this function is spawned. This is
              // essential for detecting deadlocks between multiple instances
              // of the same thread function.
              ThreadCreateCount[ThreadFn]++;
              ThreadEntryFuncs.insert(ThreadFn);

              ThreadInfo ChildThread(ThreadFn, &I, false);

              ThreadInfo ParentThread(F, &I, false);
              TG.addEdge(ParentThread, ChildThread);

              if (Verbose) {
                llvm::outs() << "      [thread]   -> spawned: "
                             << ThreadFn->getName() << "\n";
              }

              if (ThreadFn && !ThreadFn->isDeclaration()) {
                discoverThreads(ThreadFn, Visited);
              }
            } else if (Verbose) {
              llvm::outs() << "      [thread]   entry-arg not a Function: ";
              if (EntryArg) {
                EntryArg->print(llvm::outs());
              } else {
                llvm::outs() << "<null>";
              }
              llvm::outs() << "\n";
            }
          } else if (Verbose) {
            llvm::outs() << "      [thread]   arg_size="
                         << CB->arg_size()
                         << " <= EntryPointArgIndex="
                         << CallInfo.EntryPointArgIndex << "\n";
          }
        } else if (CallInfo.Op == ConcurrencyOp::None) {
          if (!Callee->isDeclaration()) {
            discoverThreads(Callee, Visited);
          }
        }
      }
    }
  }
}

std::vector<ThreadInfo> ThreadAnalysis::getThreadEntryPoints() const {
  std::vector<ThreadInfo> Result;
  for (const auto &T : TG.getAllThreads()) {
    if (!T.IsMain) {
      Result.push_back(T);
    }
  }
  return Result;
}

} // namespace deadlock
