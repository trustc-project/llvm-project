#include "LockRepresentation.h"
#include "Utils.h"
#include <algorithm>

namespace deadlock {

std::string LockInfo::getName() const {
  std::string BaseName = valueToString(Base);
  if (Offset == 0) return BaseName;
  return BaseName + "[" + std::to_string(Offset) + "]";
}

LockSet makeSingletonLockSet(const LockInfo &L) {
  LockSet S;
  S.push_back(L);
  return S;
}

LockSet intersectLockSets(const LockSet &A, const LockSet &B) {
  LockSet Result;
  for (const auto &L : A) {
    if (lockSetContains(B, L)) {
      Result.push_back(L);
    }
  }
  return Result;
}

LockSet unionLockSets(const LockSet &A, const LockSet &B) {
  LockSet Result = A;
  for (const auto &L : B) {
    if (!lockSetContains(Result, L)) {
      Result.push_back(L);
    }
  }
  return Result;
}

bool lockSetContains(const LockSet &S, const LockInfo &L) {
  for (const auto &E : S) {
    if (E == L) return true;
  }
  return false;
}

LockSet removeFromLockSet(const LockSet &S, const LockInfo &L) {
  LockSet Result;
  for (const auto &E : S) {
    if (!(E == L)) {
      Result.push_back(E);
    }
  }
  return Result;
}

std::string lockSetToString(const LockSet &S) {
  if (S.empty()) return "{}";
  std::string Result = "{";
  for (size_t i = 0; i < S.size(); ++i) {
    if (i > 0) Result += ", ";
    Result += S[i].getName();
  }
  Result += "}";
  return Result;
}

} // namespace deadlock
