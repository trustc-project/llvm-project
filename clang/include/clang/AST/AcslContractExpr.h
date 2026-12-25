//===-- AcslContractExpr.h - ACSL contract expression helpers ---*- C++ -*-===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//
//
// Helpers for the expressions of a parsed ACSL contract. They identify the
// memory read by `\old(expr)` and the short-circuit guards that control it, and
// check whether a guard has the same value in the pre- and post-state.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_AST_ACSLCONTRACTEXPR_H
#define LLVM_CLANG_AST_ACSLCONTRACTEXPR_H

#include "clang/AST/Expr.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"

namespace clang {

/// One `&&` / `||` condition that must hold for a subexpression to be
/// evaluated. `Positive` is true for `a && ...` (the right side is evaluated
/// when `a` holds) and false for `a || ...` (evaluated when `a` does not).
struct AcslOldGuard {
  const Expr *Cond;
  bool Positive;
};

/// A `\old(expr)` occurrence together with the guards that control whether the
/// postcondition reaches it.
struct AcslOldAccess {
  const CallExpr *Call;
  SmallVector<AcslOldGuard, 4> Guards;
};

/// Returns whether \p E reads memory (dereference, subscript, or `->`).
inline bool acslReadsMemory(const Expr *E) {
  if (!E)
    return false;
  if (const auto *U = dyn_cast<UnaryOperator>(E))
    if (U->getOpcode() == UO_Deref)
      return true;
  if (isa<ArraySubscriptExpr>(E))
    return true;
  if (const auto *M = dyn_cast<MemberExpr>(E))
    if (M->isArrow())
      return true;
  for (const Stmt *Child : E->children())
    if (const auto *ChildExpr = dyn_cast<Expr>(Child))
      if (acslReadsMemory(ChildExpr))
        return true;
  return false;
}

/// Returns whether \p E has a side effect that is not allowed in an ACSL
/// logic term. Volatile reads are allowed. Calls are rejected because a
/// contract expression may only refer to the two ACSL builtins.
inline bool acslHasSideEffects(const Expr *E) {
  if (!E)
    return false;
  switch (E->getStmtClass()) {
  case Stmt::CallExprClass: {
    const auto *Call = cast<CallExpr>(E);
    const FunctionDecl *FD = Call->getDirectCallee();
    if (!FD || (FD->getBuiltinID() != Builtin::BI__builtin_acsl_old &&
                FD->getBuiltinID() != Builtin::BI__builtin_acsl_result))
      return true;
    break; // Recurse into the arguments of \old / \result.
  }
  case Stmt::CompoundAssignOperatorClass:
  case Stmt::VAArgExprClass:
  case Stmt::StmtExprClass:
    return true;
  case Stmt::UnaryOperatorClass:
    if (cast<UnaryOperator>(E)->isIncrementDecrementOp())
      return true;
    break;
  case Stmt::BinaryOperatorClass:
    if (cast<BinaryOperator>(E)->isAssignmentOp())
      return true;
    break;
  default:
    break;
  }
  for (const Stmt *Child : E->children())
    if (const auto *ChildExpr = dyn_cast<Expr>(Child))
      if (acslHasSideEffects(ChildExpr))
        return true;
  return false;
}

/// Returns whether the value of \p E at the function exit is the same as its
/// value on entry, i.e. whether it can be evaluated in the pre-state.
inline bool acslEntryStable(const Expr *E) {
  if (!E)
    return false;
  E = E->IgnoreParens();
  if (isa<IntegerLiteral>(E) || isa<FloatingLiteral>(E) ||
      isa<CharacterLiteral>(E) || isa<GNUNullExpr>(E))
    return true;
  if (const auto *D = dyn_cast<DeclRefExpr>(E)) {
    // A parameter denotes its entry value in a postcondition, like \old(x).
    return isa<EnumConstantDecl>(D->getDecl()) ||
           isa<ParmVarDecl>(D->getDecl());
  }
  if (const auto *C = dyn_cast<CallExpr>(E)) {
    const FunctionDecl *FD = C->getDirectCallee();
    if (!FD)
      return false;
    // \old reads the pre-state by construction; \result does not.
    return FD->getBuiltinID() == Builtin::BI__builtin_acsl_old;
  }
  if (const auto *U = dyn_cast<UnaryOperator>(E)) {
    if (U->getOpcode() == UO_Deref)
      return false;
    return acslEntryStable(U->getSubExpr());
  }
  if (const auto *B = dyn_cast<BinaryOperator>(E))
    return acslEntryStable(B->getLHS()) && acslEntryStable(B->getRHS());
  if (const auto *C = dyn_cast<ConditionalOperator>(E))
    return acslEntryStable(C->getCond()) && acslEntryStable(C->getTrueExpr()) &&
           acslEntryStable(C->getFalseExpr());
  if (const auto *Cast = dyn_cast<CastExpr>(E))
    return acslEntryStable(Cast->getSubExpr());
  return false;
}

/// Collects every `\old(expr)` of \p E with the short-circuit guards that
/// control it. The traversal stops at `\old`, whose argument is already
/// evaluated in the pre-state.
inline void collectAcslOldAccesses(const Expr *E,
                                   ArrayRef<AcslOldGuard> Guards,
                                   SmallVectorImpl<AcslOldAccess> &Out) {
  if (!E)
    return;
  E = E->IgnoreParenImpCasts();
  if (const auto *B = dyn_cast<BinaryOperator>(E)) {
    if (B->isLogicalOp()) {
      collectAcslOldAccesses(B->getLHS(), Guards, Out);
      SmallVector<AcslOldGuard, 8> Inner(Guards.begin(), Guards.end());
      Inner.push_back({B->getLHS(), B->getOpcode() == BO_LAnd});
      collectAcslOldAccesses(B->getRHS(), Inner, Out);
      return;
    }
  }
  if (const auto *C = dyn_cast<CallExpr>(E)) {
    const FunctionDecl *FD = C->getDirectCallee();
    if (FD && FD->getBuiltinID() == Builtin::BI__builtin_acsl_old) {
      Out.push_back({C, SmallVector<AcslOldGuard, 4>(Guards.begin(),
                                                     Guards.end())});
      return;
    }
  }
  for (const Stmt *Child : E->children())
    if (const auto *ChildExpr = dyn_cast<Expr>(Child))
      collectAcslOldAccesses(ChildExpr, Guards, Out);
}

} // namespace clang

#endif // LLVM_CLANG_AST_ACSLCONTRACTEXPR_H
