#ifndef DEADLOCK_CONCURRENCY_MODEL_H
#define DEADLOCK_CONCURRENCY_MODEL_H

#include "llvm/IR/Instructions.h"
#include "llvm/IR/Function.h"
#include "llvm/ADT/StringRef.h"
#include <string>
#include <vector>

namespace deadlock {

enum class ConcurrencyOp {
  Lock,
  Unlock,
  TryLock,
  TimedLock,
  ReadLock,
  WriteLock,
  TryReadLock,
  TryWriteLock,
  ThreadCreate,
  ThreadJoin,
  LockInit,
  LockDestroy,
  ConditionWait,
  ConditionSignal,
  ConditionBroadcast,
  AtomicStart,
  AtomicEnd,
  None
};

struct ConcurrencyCallInfo {
  ConcurrencyOp Op;
  unsigned LockArgIndex;
  unsigned ThreadIdArgIndex;
  unsigned EntryPointArgIndex;
  unsigned ThreadArgArgIndex;
  unsigned CondArgIndex;
  unsigned CondLockArgIndex;
  std::string FunctionName;

  ConcurrencyCallInfo()
    : Op(ConcurrencyOp::None), LockArgIndex(0),
      ThreadIdArgIndex(0), EntryPointArgIndex(0),
      ThreadArgArgIndex(0), CondArgIndex(0), CondLockArgIndex(0) {}
};

class ConcurrencyModel {
public:
  static ConcurrencyModel &getInstance();

  ConcurrencyCallInfo classifyCall(const llvm::Function *Callee) const;
  ConcurrencyCallInfo classifyCall(llvm::StringRef Name) const;

  bool isLockFunction(llvm::StringRef Name) const;
  bool isUnlockFunction(llvm::StringRef Name) const;
  bool isThreadCreateFunction(llvm::StringRef Name) const;
  bool isThreadJoinFunction(llvm::StringRef Name) const;
  bool isBlockingLock(llvm::StringRef Name) const;
  bool isConditionFunction(llvm::StringRef Name) const;

  std::string getFunctionName(unsigned Idx) const;

private:
  ConcurrencyModel();

  void initLockFunctions();
  void initThreadFunctions();
  void initConditionFunctions();

  struct LockFunctionInfo {
    std::string Name;
    unsigned LockArgIndex;
    ConcurrencyOp Op;
  };

  struct ThreadFunctionInfo {
    std::string Name;
    unsigned ThreadIdArgIndex;
    unsigned EntryPointArgIndex;
    unsigned ThreadArgArgIndex;
  };

  std::vector<LockFunctionInfo> LockFunctions;
  std::vector<LockFunctionInfo> UnlockFunctions;
  std::vector<LockFunctionInfo> TryLockFunctions;
  std::vector<ThreadFunctionInfo> ThreadCreateFunctions;
  std::vector<std::string> ThreadJoinFunctions;
  std::vector<std::string> LockInitFunctions;
  std::vector<std::string> LockDestroyFunctions;

  // Condition variable functions.
  // pthread_cond_wait(cond, mutex): atomically releases mutex and waits
  //   on cond; re-acquires mutex when signaled. Modelled as Unlock(mutex)
  //   followed by Lock(mutex) for lockset purposes, but the wait itself
  //   is a blocking operation that can deadlock if no signal arrives.
  // pthread_cond_signal/broadcast(cond): wakes waiters on cond.
  struct CondFunctionInfo {
    std::string Name;
    unsigned CondArgIndex;
    unsigned MutexArgIndex; // 0 for signal/broadcast (no mutex arg)
    ConcurrencyOp Op;
  };
  std::vector<CondFunctionInfo> CondFunctions;
};

} // namespace deadlock

#endif
