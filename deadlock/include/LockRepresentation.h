#ifndef DEADLOCK_LOCK_REPRESENTATION_H
#define DEADLOCK_LOCK_REPRESENTATION_H

#include "llvm/IR/Value.h"
#include "llvm/IR/Instructions.h"
#include "llvm/ADT/DenseMap.h"
#include <string>
#include <vector>

namespace deadlock {

enum class LockKind {
  Blocking,
  NonBlocking,
  ReadLock,
  WriteLock,
  Reentrant,
  ConditionVar  // Condition variable (cond_wait/cond_signal) - not a real lock
};

struct LockInfo {
  const llvm::Value *Base;
  int64_t Offset;
  LockKind Kind;
  const llvm::Instruction *SourceInst;

  LockInfo()
    : Base(nullptr), Offset(0), Kind(LockKind::Blocking), SourceInst(nullptr) {}

  LockInfo(const llvm::Value *B, int64_t Off, LockKind K,
           const llvm::Instruction *SI = nullptr)
    : Base(B), Offset(Off), Kind(K), SourceInst(SI) {}

  bool operator==(const LockInfo &Other) const {
    return Base == Other.Base && Offset == Other.Offset;
  }

  bool operator<(const LockInfo &Other) const {
    if (Base != Other.Base) return Base < Other.Base;
    return Offset < Other.Offset;
  }

  bool isBlocking() const {
    return Kind == LockKind::Blocking ||
           Kind == LockKind::WriteLock ||
           Kind == LockKind::ReadLock;
  }

  bool isNonBlocking() const {
    return Kind == LockKind::NonBlocking;
  }

  bool isReadLock() const { return Kind == LockKind::ReadLock; }
  bool isWriteLock() const { return Kind == LockKind::WriteLock; }
  bool isReentrant() const { return Kind == LockKind::Reentrant; }
  bool isMutex() const { return Kind == LockKind::Blocking; }
  bool isConditionVar() const { return Kind == LockKind::ConditionVar; }

  std::string getName() const;
};

struct LockInfoHash {
  size_t operator()(const LockInfo &L) const {
    size_t h1 = std::hash<const llvm::Value *>{}(L.Base);
    size_t h2 = std::hash<int64_t>{}(L.Offset);
    return h1 ^ (h2 << 1);
  }
};

using LockSet = std::vector<LockInfo>;

LockSet makeSingletonLockSet(const LockInfo &L);
LockSet intersectLockSets(const LockSet &A, const LockSet &B);
LockSet unionLockSets(const LockSet &A, const LockSet &B);
bool lockSetContains(const LockSet &S, const LockInfo &L);
LockSet removeFromLockSet(const LockSet &S, const LockInfo &L);

std::string lockSetToString(const LockSet &S);

} // namespace deadlock

#endif
