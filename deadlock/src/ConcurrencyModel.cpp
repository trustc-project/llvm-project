#include "ConcurrencyModel.h"

namespace deadlock {

ConcurrencyModel &ConcurrencyModel::getInstance() {
  static ConcurrencyModel Instance;
  return Instance;
}

ConcurrencyModel::ConcurrencyModel() {
  initLockFunctions();
  initThreadFunctions();
  initConditionFunctions();
}

void ConcurrencyModel::initLockFunctions() {
  LockFunctions = {
    {"pthread_mutex_lock", 0, ConcurrencyOp::Lock},
    {"pthread_spin_lock", 0, ConcurrencyOp::Lock},
    {"pthread_rwlock_wrlock", 0, ConcurrencyOp::WriteLock},
    {"pthread_rwlock_rdlock", 0, ConcurrencyOp::ReadLock},
    {"pthread_mutex_timedlock", 0, ConcurrencyOp::TimedLock},
    {"pthread_mutex_trylock", 0, ConcurrencyOp::TryLock},
    {"pthread_spin_trylock", 0, ConcurrencyOp::TryLock},
    {"pthread_rwlock_tryrdlock", 0, ConcurrencyOp::TryReadLock},
    {"pthread_rwlock_trywrlock", 0, ConcurrencyOp::TryWriteLock},
    {"sem_wait", 0, ConcurrencyOp::Lock},
    {"sem_timedwait", 0, ConcurrencyOp::TimedLock},
  };

  UnlockFunctions = {
    {"pthread_mutex_unlock", 0, ConcurrencyOp::Unlock},
    {"pthread_spin_unlock", 0, ConcurrencyOp::Unlock},
    {"pthread_rwlock_unlock", 0, ConcurrencyOp::Unlock},
    {"sem_post", 0, ConcurrencyOp::Unlock},
  };

  LockInitFunctions = {
    "pthread_mutex_init",
    "pthread_spin_init",
    "pthread_rwlock_init",
    "sem_init",
  };

  LockDestroyFunctions = {
    "pthread_mutex_destroy",
    "pthread_spin_destroy",
    "pthread_rwlock_destroy",
    "sem_destroy",
  };
}

void ConcurrencyModel::initThreadFunctions() {
  ThreadCreateFunctions = {
    {"pthread_create", 0, 2, 3},
  };

  ThreadJoinFunctions = {
    "pthread_join",
  };
}

void ConcurrencyModel::initConditionFunctions() {
  // pthread_cond_wait(cond, mutex):
  //   arg0 = condition variable, arg1 = mutex
  //   Modelled as ConditionWait - the mutex is released and the thread
  //   blocks until the condition is signalled, then re-acquires the mutex.
  CondFunctions = {
    {"pthread_cond_wait", 0, 1, ConcurrencyOp::ConditionWait},
    {"pthread_cond_timedwait", 0, 1, ConcurrencyOp::ConditionWait},
    // signal/broadcast take only the condition variable (arg0).
    {"pthread_cond_signal", 0, 0, ConcurrencyOp::ConditionSignal},
    {"pthread_cond_broadcast", 0, 0, ConcurrencyOp::ConditionBroadcast},
  };
}

ConcurrencyCallInfo ConcurrencyModel::classifyCall(llvm::StringRef Name) const {
  ConcurrencyCallInfo Info;
  Info.FunctionName = Name.str();

  std::string NameStr = Name.str();

  for (const auto &LF : LockFunctions) {
    if (LF.Name == NameStr) {
      Info.Op = LF.Op;
      Info.LockArgIndex = LF.LockArgIndex;
      return Info;
    }
  }

  for (const auto &UF : UnlockFunctions) {
    if (UF.Name == NameStr) {
      Info.Op = UF.Op;
      Info.LockArgIndex = UF.LockArgIndex;
      return Info;
    }
  }

  for (const auto &TF : ThreadCreateFunctions) {
    if (TF.Name == NameStr) {
      Info.Op = ConcurrencyOp::ThreadCreate;
      Info.ThreadIdArgIndex = TF.ThreadIdArgIndex;
      Info.EntryPointArgIndex = TF.EntryPointArgIndex;
      Info.ThreadArgArgIndex = TF.ThreadArgArgIndex;
      return Info;
    }
  }

  for (const auto &TJF : ThreadJoinFunctions) {
    if (TJF == NameStr) {
      Info.Op = ConcurrencyOp::ThreadJoin;
      Info.ThreadIdArgIndex = 0;
      return Info;
    }
  }

  for (const auto &LI : LockInitFunctions) {
    if (LI == NameStr) {
      Info.Op = ConcurrencyOp::LockInit;
      Info.LockArgIndex = 0;
      return Info;
    }
  }

  for (const auto &LD : LockDestroyFunctions) {
    if (LD == NameStr) {
      Info.Op = ConcurrencyOp::LockDestroy;
      Info.LockArgIndex = 0;
      return Info;
    }
  }

  // Condition variable functions.
  for (const auto &CF : CondFunctions) {
    if (CF.Name == NameStr) {
      Info.Op = CF.Op;
      Info.CondArgIndex = CF.CondArgIndex;
      Info.CondLockArgIndex = CF.MutexArgIndex;
      return Info;
    }
  }

  return Info;
}

ConcurrencyCallInfo ConcurrencyModel::classifyCall(
    const llvm::Function *Callee) const {
  if (!Callee) {
    ConcurrencyCallInfo Info;
    return Info;
  }
  return classifyCall(Callee->getName());
}

bool ConcurrencyModel::isLockFunction(llvm::StringRef Name) const {
  std::string N = Name.str();
  for (const auto &LF : LockFunctions) {
    if (LF.Name == N) return true;
  }
  return false;
}

bool ConcurrencyModel::isUnlockFunction(llvm::StringRef Name) const {
  std::string N = Name.str();
  for (const auto &UF : UnlockFunctions) {
    if (UF.Name == N) return true;
  }
  return false;
}

bool ConcurrencyModel::isThreadCreateFunction(llvm::StringRef Name) const {
  std::string N = Name.str();
  for (const auto &TF : ThreadCreateFunctions) {
    if (TF.Name == N) return true;
  }
  return false;
}

bool ConcurrencyModel::isThreadJoinFunction(llvm::StringRef Name) const {
  std::string N = Name.str();
  for (const auto &TJF : ThreadJoinFunctions) {
    if (TJF == N) return true;
  }
  return false;
}

bool ConcurrencyModel::isBlockingLock(llvm::StringRef Name) const {
  auto Info = classifyCall(Name);
  return Info.Op == ConcurrencyOp::Lock ||
         Info.Op == ConcurrencyOp::ReadLock ||
         Info.Op == ConcurrencyOp::WriteLock;
}

bool ConcurrencyModel::isConditionFunction(llvm::StringRef Name) const {
  auto Info = classifyCall(Name);
  return Info.Op == ConcurrencyOp::ConditionWait ||
         Info.Op == ConcurrencyOp::ConditionSignal ||
         Info.Op == ConcurrencyOp::ConditionBroadcast;
}

std::string ConcurrencyModel::getFunctionName(unsigned Idx) const {
  return "unknown";
}

} // namespace deadlock
