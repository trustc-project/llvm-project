//===- TCBorrowChecker.cpp - Borrow Check for Source CFGs -*- TC --*--------//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements TC borrow checker for source-level CFGs.
//
//===----------------------------------------------------------------------===//

#if ENABLE_TC

#include "clang/Analysis/Analyses/TC/TCBorrowChecker.h"
#include "clang/Analysis/Analyses/ThreadSafetyCommon.h"
#include "clang/AST/Attr.h"
#include "clang/AST/TC/TypeTraversal.h"
#include "clang/AST/StmtVisitor.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace clang;
using namespace clang::borrow;

namespace {
// === Direction H: helpers for binding a guarded borrow to the lock interval ===
// A borrow taken from a GUARDED_BY(L) field records its lock as (base, field):
// e.g. `d->mu` is recorded as base=`d`, field=`mu`. The table is keyed by the
// borrow's RegionName (RNR), filled at the borrow site (VisitUnaryAddrConst/Mut)
// and looked up after Solve() in Check() via AB->RNR.
struct GuardLock {
  const ValueDecl *lockDecl;  // FieldDecl (sibling-field lock) or VarDecl (global)
  const Expr *inst;           // containing instance for a field lock; null if global
  bool instIsPtr;             // true when `inst` is the pointer to the instance
  // Attribute and access context for matching free-function release contracts.
  const Expr *lockExpr = nullptr;
  const MemberExpr *access = nullptr;
};

// Canonical "containing instance" of a member access. Normalizes `a->f` and
// `(*a).f` to the same key (the pointer `a`), so writing the lock as
// `(*d).mu.unlock()` still matches a borrow of `d->counter`. IsPtr is set true
// for the pointer-reached cases and false for a direct object `obj.f`.
static const Expr *instanceOf(const MemberExpr *ME, bool &IsPtr) {
  const Expr *B = ME->getBase()->IgnoreParenImpCasts();
  if (ME->isArrow()) {
    IsPtr = true;
    return B;
  }
  if (const auto *UO = dyn_cast<UnaryOperator>(B))
    if (UO->getOpcode() == UO_Deref) {
      IsPtr = true;
      return UO->getSubExpr()->IgnoreParenImpCasts();
    }
  IsPtr = false;
  return B;
}
static std::map<RegionName, GuardLock> GuardedLoanByRegion;

// Resolve the callee: plain call, or member-function-pointer call `d->mu.unlock()`.
static const FunctionDecl *getCalleeDeclLoose(const CallExpr *CE) {
  if (const FunctionDecl *FD = CE->getDirectCallee())
    return FD;
  const Expr *Callee = CE->getCallee()->IgnoreParenImpCasts();
  if (const auto *ME = dyn_cast<MemberExpr>(Callee))
    return dyn_cast<FunctionDecl>(ME->getMemberDecl());
  return nullptr;
}

// Preserve the existing receiver-based identity for TC member unlock calls.
static void getReleaseLocks(const CallExpr *CE,
                            llvm::SmallVectorImpl<GuardLock> &Locks) {
  const FunctionDecl *FD = getCalleeDeclLoose(CE);
  if (!FD || !FD->hasAttr<ReleaseCapabilityAttr>())
    return;
  const Expr *Callee = CE->getCallee()->IgnoreParenImpCasts();
  const auto *ME = dyn_cast<MemberExpr>(Callee);
  if (!ME)
    return;
  const Expr *Recv = ME->getBase()->IgnoreParenImpCasts();
  // `obj.lk.unlock()` / `obj->lk.unlock()`: a sibling-field lock.
  if (const auto *LockME = dyn_cast<MemberExpr>(Recv)) {
    const auto *FieldLock = dyn_cast<FieldDecl>(LockME->getMemberDecl());
    if (!FieldLock)
      return;
    bool InstIsPtr = false;
    const Expr *Inst = instanceOf(LockME, InstIsPtr);
    Locks.push_back({FieldLock, Inst, InstIsPtr});
    return;
  }
  // `g_mu.unlock()`: a global lock object.
  if (const auto *DRE = dyn_cast<DeclRefExpr>(Recv)) {
    const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
    if (VD && VD->hasGlobalStorage())
      Locks.push_back({VD->getCanonicalDecl(), nullptr, false});
  }
}

// Normalize capability paths and recover the source of pointer temporaries
// introduced by BorrowCheckerPrologue. Only these single-assignment synthetic
// variables may be expanded; a user variable can have changed since its init.
//
// Return null for unsupported nodes. In particular, Undefined and Literal TIL
// nodes must not match merely because both failed translation or carry different
// literal indices. Direct member releases retain their existing AST matcher.
static threadSafety::til::SExpr *resolveLockPath(
    const threadSafety::til::SExpr *E, threadSafety::SExprBuilder &Builder,
    threadSafety::til::MemRegionRef Arena) {
  using namespace threadSafety::til;
  if (!E)
    return nullptr;
  if (const auto *L = dyn_cast<LiteralPtr>(E)) {
    const auto *VD = dyn_cast<VarDecl>(L->clangDecl());
    if (VD && VD->getLocation().isInvalid() &&
        VD->getName().startswith("_borrowck_tmp_") &&
        VD->getType()->isPointerType() && VD->hasInit())
      return resolveLockPath(Builder.translate(VD->getInit(), nullptr),
                             Builder, Arena);
    return const_cast<LiteralPtr *>(L);
  }
  if (const auto *P = dyn_cast<Project>(E)) {
    if (auto *Base = resolveLockPath(P->record(), Builder, Arena)) {
      auto *Result = new (Arena) Project(Base, P->clangDecl());
      Result->setArrow(P->isArrow());
      return Result;
    }
    return nullptr;
  }
  if (const auto *A = dyn_cast<SApply>(E)) {
    auto *Base = resolveLockPath(A->sfun(), Builder, Arena);
    auto *Arg = A->isDelegation() ? resolveLockPath(A->arg(), Builder, Arena)
                                 : nullptr;
    if (!Base || (A->isDelegation() && !Arg))
      return nullptr;
    return new (Arena) SApply(Base, Arg);
  }
  return nullptr;
}

static threadSafety::CapabilityExpr resolveLock(
    threadSafety::CapabilityExpr Lock, threadSafety::SExprBuilder &Builder,
    threadSafety::til::MemRegionRef Arena) {
  return {resolveLockPath(Lock.sexpr(), Builder, Arena), Lock.getKind(),
          Lock.negative()};
}

// Structural equivalence of expressions (canonical Profile), used to compare
// the base of two locks.
static bool exprEquiv(const Expr *A, const Expr *B, const ASTContext &Ctx) {
  if (A == B)
    return true;
  if (!A || !B)
    return false;
  llvm::FoldingSetNodeID IA, IB;
  A->Profile(IA, Ctx, /*Canonical=*/true);
  B->Profile(IB, Ctx, /*Canonical=*/true);
  return IA == IB;
}

// If E is the address-of subexpr of a GUARDED_BY(L) field, register its lock
// under RN.
// Shared backend: given the guarded field's MemberExpr and the lock argument
// from its (PT_)GUARDED_BY attribute, register the loan's lock under RN.
static void registerLockFor(RegionName RN, const MemberExpr *FieldME,
                            const Expr *LockArg) {
  const Expr *Arg = LockArg->IgnoreParenImpCasts();
  const ValueDecl *LockDecl = nullptr;
  if (const auto *DRE = dyn_cast<DeclRefExpr>(Arg))
    LockDecl = dyn_cast<ValueDecl>(DRE->getDecl());
  else if (const auto *LockME = dyn_cast<MemberExpr>(Arg))
    LockDecl = dyn_cast<ValueDecl>(LockME->getMemberDecl());
  // The lock is either a sibling field (FieldDecl) or a global (VarDecl).
  if (!LockDecl || (!isa<FieldDecl>(LockDecl) && !isa<VarDecl>(LockDecl)))
    return;
  if (const auto *VD = dyn_cast<VarDecl>(LockDecl))
    LockDecl = VD->getCanonicalDecl();
  const Expr *inst = nullptr;
  bool isPtr = false;
  if (isa<FieldDecl>(LockDecl)) {
    if (!FieldME)
      return;
    inst = instanceOf(FieldME, isPtr);
  }
  GuardedLoanByRegion[RN] = {LockDecl, inst, isPtr, LockArg, FieldME};
}

// GUARDED_BY: borrowing a protected field or global variable.
static void registerGuard(Expr *E, RegionName RN) {
  E = E->IgnoreParenImpCasts();
  const ValueDecl *GuardedDecl = nullptr;
  const MemberExpr *FieldME = nullptr;
  if (const auto *ME = dyn_cast<MemberExpr>(E)) {
    FieldME = ME;
    GuardedDecl = dyn_cast<FieldDecl>(ME->getMemberDecl());
  } else if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
    GuardedDecl = dyn_cast<VarDecl>(DRE->getDecl());
  }
  if (!GuardedDecl)
    return;
  const auto *GA = GuardedDecl->getAttr<GuardedByAttr>();
  if (!GA || !GA->getArg())
    return;
  registerLockFor(RN, FieldME, GA->getArg());
}

// PT_GUARDED_BY: borrowing the pointee of a guarded pointer field
// (&_Mut *d->buf / &_Const *d->buf). The pointer field carries PtGuardedByAttr;
// E is the pointer field expression (the subexpr of the deref-borrow).
static void registerGuardPt(Expr *E, RegionName RN) {
  E = E->IgnoreParenImpCasts();
  const ValueDecl *GuardedDecl = nullptr;
  const MemberExpr *FieldME = nullptr;
  if (const auto *ME = dyn_cast<MemberExpr>(E)) {
    FieldME = ME;
    GuardedDecl = dyn_cast<FieldDecl>(ME->getMemberDecl());
  } else if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
    GuardedDecl = dyn_cast<VarDecl>(DRE->getDecl());
  }
  if (!GuardedDecl)
    return;
  const auto *GA = GuardedDecl->getAttr<PtGuardedByAttr>();
  if (!GA || !GA->getArg())
    return;
  registerLockFor(RN, FieldME, GA->getArg());
}
} // namespace

namespace {
bool IsTrackedType(QualType Type) { return hasBorrowedSubobject(Type); }

} // namespace

namespace {
/// Given a statement, returns the corresponding (defs, uses).
///
/// The `defs` contains variables whose current value is completely
/// overwritten, and the `uses` contains variables whose current value is used.
/// Note that a variable may exist in both sets.
class DefUse : public clang::StmtVisitor<DefUse> {
  enum { None, Def, Use } Action;
  bool isAssign = false;
  llvm::SmallVector<VarDecl *> defs;
  llvm::SmallVector<VarDecl *> uses;

public:
  DefUse(Stmt *S) {
    Action = None;
    Visit(S);
  }

  const llvm::SmallVector<VarDecl *> &getDefs() const { return defs; }
  const llvm::SmallVector<VarDecl *> &getUses() const { return uses; }

  void VisitBinaryOperator(BinaryOperator *BO);
  void VisitBinAssign(BinaryOperator *BO);
  void VisitCallExpr(CallExpr *CE);
  void VisitDeclRefExpr(DeclRefExpr *DRE);
  void VisitDeclStmt(DeclStmt *DS);
  void VisitMemberExpr(MemberExpr *ME);
  void VisitReturnStmt(ReturnStmt *RS);
  void VisitStmt(Stmt *S);
  void VisitUnaryDeref(UnaryOperator *UO);
  void VisitUnaryOperator(UnaryOperator *UO);
};
} // namespace

void DefUse::VisitBinaryOperator(BinaryOperator *BO) {
  auto Opcode = BO->getOpcode();
  if ((Opcode >= BO_Mul && Opcode <= BO_Shr) ||
      (Opcode >= BO_And && Opcode <= BO_LOr) ||
      (Opcode >= BO_LT && Opcode <= BO_NE)) {
    Action = Use;
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  } else if (Opcode >= BO_MulAssign && Opcode <= BO_OrAssign) {
    Action = Def;
    Visit(BO->getLHS());
    Action = Use;
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  }
}

void DefUse::VisitBinAssign(BinaryOperator *BO) {
  Action = Def;
  llvm::SaveAndRestore<bool> save_is_assign(isAssign, true);
  Visit(BO->getLHS());
  Action = Use;
  Visit(BO->getRHS());
}

void DefUse::VisitCallExpr(CallExpr *CE) {
  Action = Use;
  for (Expr *E : CE->arguments()) {
    Visit(E);
  }
}

void DefUse::VisitDeclRefExpr(DeclRefExpr *DRE) {
  if (VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
    if (Action == Def) {
      defs.push_back(VD);
    } else if (Action == Use) {
      uses.push_back(VD);
    }
  }
}

void DefUse::VisitDeclStmt(DeclStmt *DS) {
  for (Decl *D : DS->decls()) {
    if (VarDecl *VD = dyn_cast<VarDecl>(D)) {
      defs.push_back(VD);
      if (VD->hasInit()) {
        Action = Use;
        Visit(VD->getInit());
      }
    }
  }
}

void DefUse::VisitMemberExpr(MemberExpr *ME) {
  /// When you have `p = ...`, which variable is reassigned?
  /// If `p` is `x`, then `x` is. Otherwise, nothing.
  /// When you have `p = ...`, which variable is read?
  /// If `p` is `x.a`, then `x` is. Otherwise, nothing.
  if (Action == Def && isAssign)
    Action = Use;
  if (Action == Use)
    Visit(ME->getBase());
}

void DefUse::VisitReturnStmt(ReturnStmt *RS) {
  Action = Use;
  if (Expr *RV = RS->getRetValue()) {
    Visit(RV);
  }
}

void DefUse::VisitStmt(Stmt *S) {
  for (auto *C : S->children()) {
    if (C)
      Visit(C);
  }
}

void DefUse::VisitUnaryDeref(UnaryOperator *UO) {
  Action = Use;
  Visit(UO->getSubExpr());
}

void DefUse::VisitUnaryOperator(UnaryOperator *UO) {
  if (UO->isIncrementDecrementOp()) {
    Action = Def;
    Visit(UO->getSubExpr());
    Action = Use;
    Visit(UO->getSubExpr());
  } else {
    Visit(UO->getSubExpr());
  }
}

namespace {
/// Given a statement, extract and generate actions.
///
/// Due to the complexity of AST nodes, implementing the borrow checker becomes
/// challenging, so it is necessary to parse out the corresponding actions to
/// simplify the algorithm implementations.
///
/// We classify each statement into six type of actions, with each statement
/// corresponding to one or more actions.
class ActionExtract : public clang::StmtVisitor<ActionExtract> {
  RegionCheck &rc;
  std::vector<std::unique_ptr<Action>> actions;
  std::vector<std::unique_ptr<Path>> Sources;
  std::unique_ptr<Path> Src = nullptr;
  std::unique_ptr<Path> Dest = nullptr;
  RegionName RNL;
  RegionName RNR;
  borrow::BorrowKind BK;
  Action::ActionKind Kind = Action::Noop;
  enum { LHS, RHS } op;
  unsigned pathDepth = 0;
  Decl *D = nullptr;
  bool isArrow = false;
  bool BuildOnGet = true;

  void Reset() {
    Sources.clear();
    Src = nullptr;
    Dest = nullptr;
    RNL = RegionName();
    RNR = RegionName();
    Kind = Action::Noop;
    op = LHS;
    pathDepth = 0;
    D = nullptr;
    isArrow = false;
  }

  void BuildAction() {
    switch (Kind) {
    case Action::Assign: {
      assert(!RNL.isInvalid() && !RNR.isInvalid() &&
             "do not expect a invalid region name!");
      RegionName DerefRN = RegionName::Create();

      std::vector<std::unique_ptr<Path>> DerefSources =
          ProcessDeref(Dest->ty, Sources[0]);
      actions.emplace_back(std::make_unique<ActionAssign>(
          std::move(Dest), RNL, RNR, std::move(Sources[0]), DerefRN,
          std::move(DerefSources)));
      break;
    }
    case Action::Borrow: {
      assert(!RNL.isInvalid() && !RNR.isInvalid() &&
             "do not expect a invalid region name!");
      actions.emplace_back(std::make_unique<ActionBorrow>(
          std::move(Dest), RNL, RNR, BK, std::move(Sources[0])));
      break;
    }
    case Action::Init: {
      if (IsTrackedType(Dest->ty)) {
        GenerateImplicitAssign();
        actions.insert(
            actions.begin(),
            std::make_unique<ActionInit>(std::move(Dest), std::move(Sources)));
      } else {
        std::vector<std::unique_ptr<Path>> DerefSources;
        for (const std::unique_ptr<Path> &Source : Sources) {
          QualType QT = Source->ty;
          std::vector<std::unique_ptr<Path>> Derefs = ProcessDeref(QT, Source);
          DerefSources.insert(DerefSources.end(),
                              std::make_move_iterator(Derefs.begin()),
                              std::make_move_iterator(Derefs.end()));
        }
        actions.emplace_back(std::make_unique<ActionInit>(
            std::move(Dest), std::move(Sources), std::move(DerefSources)));
      }
      break;
    };
    case Action::StorageDead: {
      actions.emplace_back(
          std::make_unique<ActionStorageDead>(std::move(Dest)));
      break;
    }
    case Action::Use: {
      std::vector<std::unique_ptr<Path>> DerefSources;
      for (const std::unique_ptr<Path> &Source : Sources) {
        QualType QT = Source->ty;
        std::vector<std::unique_ptr<Path>> Derefs = ProcessDeref(QT, Source);
        DerefSources.insert(DerefSources.end(),
                            std::make_move_iterator(Derefs.begin()),
                            std::make_move_iterator(Derefs.end()));
      }
      actions.emplace_back(std::make_unique<ActionUse>(
          std::move(Sources), std::move(DerefSources)));
      break;
    }
    default: {
      actions.emplace_back(std::make_unique<ActionNoop>());
      break;
    }
    }

    Reset();
  }

  std::vector<std::unique_ptr<Path>>
  ProcessDeref(QualType QT, const std::unique_ptr<Path> &path) {
    std::vector<std::unique_ptr<Path>> Res;
    if (QT.isBorrowQualified()) {
      std::unique_ptr<Path> DerefSource = std::make_unique<Path>(*path);
      DerefSource = std::make_unique<Path>(std::move(DerefSource), "*",
                                           DerefSource->ty->getPointeeType(),
                                           DerefSource->Location);
      Res.emplace_back(std::move(DerefSource));
    } else if (QT->withBorrowFields()) {
      const RecordType *RT = dyn_cast<RecordType>(QT.getCanonicalType());
      RecursiveForFields(RT, Res, path);
    }
    return Res;
  }

  // Traverse the field of record type and create implicit dereferences.
  void RecursiveForFields(const RecordType *RT,
                          std::vector<std::unique_ptr<Path>> &Res,
                          const std::unique_ptr<Path> &Base) {
    for (FieldDecl *FD : RT->getDecl()->fields()) {
      std::unique_ptr<Path> Deref = std::make_unique<Path>(*Base);
      Deref = std::make_unique<Path>(std::move(Deref), FD->getName().str(),
                                     FD->getType(), Deref->Location);
      if (FD->getType().isBorrowQualified()) {
        Deref = std::make_unique<Path>(std::move(Deref), "*",
                                       Deref->ty->getPointeeType(),
                                       Deref->Location);
        Res.emplace_back(std::move(Deref));
      }
      if (FD->getType()->withBorrowFields()) {
        const RecordType *rt =
            dyn_cast<RecordType>(FD->getType().getCanonicalType());
        RecursiveForFields(rt, Res, Deref);
      }
    }
  }

  void GenerateImplicitAssign() {
    RegionName DerefRN = RegionName::Create();
    for (const std::unique_ptr<Path> &Source : Sources) {
      if (IsTrackedType(Source->ty) && Source->D != nullptr) {
        std::unique_ptr<Path> DestCopy = std::make_unique<Path>(*Dest);
        std::unique_ptr<Path> SourceCopy = std::make_unique<Path>(*Source);
        assert(Source->D != nullptr && "expected non nullptr");
        RegionName SourceRN = rc.getRegionName(Source->D);
        assert(!SourceRN.isInvalid() && "expected valid region name");
        std::vector<std::unique_ptr<Path>> DerefSources =
            ProcessDeref(SourceCopy->ty, Source);
        actions.emplace_back(std::make_unique<ActionAssign>(
            std::move(DestCopy), RNL, SourceRN, std::move(SourceCopy), DerefRN,
            std::move(DerefSources)));
      }
    }
  }

  void VisitIncrementDecrementOp(UnaryOperator *UO) {
    Kind = Action::Init;
    op = LHS;
    Visit(UO->getSubExpr());
    op = RHS;
    Visit(UO->getSubExpr());
  }

public:
  ActionExtract(Stmt *S, const VarDecl *VD, SourceLocation LifetimeEndsLoc,
                RegionCheck &rc)
      : rc(rc) {
    /// For CFGLifetimeEnds, just create an `ActionStorageDead`.
    if (VD) {
      Kind = Action::StorageDead;
      Dest = std::make_unique<Path>(VD->getName().str(), VD->getType(),
                                    LifetimeEndsLoc);
    } else {
      Visit(S);
    }
  }

  ~ActionExtract() = default;

  std::vector<std::unique_ptr<Action>> GetAction() {
    if (BuildOnGet)
      BuildAction();

    return std::move(actions);
  }

  void VisitArraySubscriptExprOrUnaryDeref(Expr *E, Expr *SubExpr);
  void VisitArraySubscriptExpr(ArraySubscriptExpr *ASE);
  void VisitBinaryOperator(BinaryOperator *BO);
  void VisitBinAssign(BinaryOperator *BO);
  void VisitCallExpr(CallExpr *CE);
  void VisitCStyleCastExpr(CStyleCastExpr *CSCE);
  void VisitDeclRefExpr(DeclRefExpr *DRE);
  void VisitDeclStmt(DeclStmt *DS);
  void VisitInitListExpr(InitListExpr *ILE);
  void VisitMemberExpr(MemberExpr *ME);
  void VisitReturnStmt(ReturnStmt *RS);
  void VisitStmt(Stmt *S);
  void VisitUnaryAddrConst(UnaryOperator *UO);
  void VisitUnaryAddrConstDeref(UnaryOperator *UO);
  void VisitUnaryAddrMut(UnaryOperator *UO);
  void VisitUnaryAddrMutDeref(UnaryOperator *UO);
  void VisitUnaryDeref(UnaryOperator *UO);
  void VisitUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr *UE);
  void VisitUnaryPostDec(UnaryOperator *UO);
  void VisitUnaryPostInc(UnaryOperator *UO);
  void VisitUnaryPreDec(UnaryOperator *UO);
  void VisitUnaryPreInc(UnaryOperator *UO);
};
} // namespace

void ActionExtract::VisitArraySubscriptExpr(ArraySubscriptExpr *ASE) {
  VisitArraySubscriptExprOrUnaryDeref(ASE, ASE->getBase());
}

void ActionExtract::VisitBinaryOperator(BinaryOperator *BO) {
  auto Opcode = BO->getOpcode();
  if ((Opcode >= BO_Mul && Opcode <= BO_Shr) ||
      (Opcode >= BO_And && Opcode <= BO_LOr)) {
    op = RHS;
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  } else if (Opcode >= BO_LT && Opcode <= BO_NE) {
    Kind = Action::Use;
    op = RHS;
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  } else if (Opcode >= BO_MulAssign && Opcode <= BO_OrAssign) {
    Kind = Action::Init;
    op = LHS;
    Visit(BO->getLHS());
    op = RHS;
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  }
}

void ActionExtract::VisitBinAssign(BinaryOperator *BO) {
  if (BO->getType()->isStructureType() && IsTrackedType(BO->getType()) &&
      isa<CompoundLiteralExpr>(BO->getRHS()->IgnoreImpCasts())) {
    BuildOnGet = false;
    op = LHS;
    Visit(BO->getLHS());
    op = RHS;
    Visit(BO->getRHS());
  } else {
    Kind = Action::Assign;
    op = LHS;
    Visit(BO->getLHS());
    op = RHS;
    Visit(BO->getRHS());
    // ActionAssign should only be used when assigning borrow-qualified types.
    // If the assignment type itself is not tracked, use ActionInit.
    if (RNL.isInvalid() || RNR.isInvalid() || Sources.empty() ||
        !IsTrackedType(BO->getType()))
      Kind = Action::Init;
  }
}

void ActionExtract::VisitCallExpr(CallExpr *CE) {
  if (Kind == Action::Noop)
    Kind = Action::Use;
  else if (Dest != nullptr)
    Kind = Action::Init;
  op = RHS;
  for (Expr *E : CE->arguments()) {
    Visit(E);
  }
}

void ActionExtract::VisitCStyleCastExpr(CStyleCastExpr *CSCE) {
  if (CStyleCastExpr *sub =
          dyn_cast<CStyleCastExpr>(CSCE->getSubExpr()->IgnoreParens())) {
    if (sub->getCastKind() == CK_NullToPointer) {
      return;
    }
  }
  Visit(CSCE->getSubExpr());
  if (op == RHS) {
    if (CSCE->getType().isBorrowQualified()) {
      if (!Sources.empty() && Sources[0] != nullptr) {
        RNR = rc.getRegionName(CSCE);
        if (CSCE->getType().isConstBorrow()) {
          BK = borrow::BorrowKind::Shared;
        } else {
          BK = borrow::BorrowKind::Mut;
        }
        if (!Sources[0]->ty.isBorrowQualified()) {
          Kind = Action::Borrow;
        }
        bool AddDeref = false;
        if (Dest) {
          AddDeref = Sources[0]->ty != Dest->ty->getPointeeType();
        }
        if (UnaryOperator *Sub = dyn_cast<UnaryOperator>(
                CSCE->getSubExpr()->IgnoreParenImpCasts())) {
          if (Sub->getOpcode() == UO_AddrOf) {
            // If the sub expr of a CStyleCastExpr is UO_AddrOf such as
            // `(int* borrow)&x`, don't add dereference.
            AddDeref = false;
          }
        }
        if (AddDeref) {
          std::unique_ptr<Path> Deref = std::make_unique<Path>(
              std::move(Sources[0]), "*", CSCE->getType(), CSCE->getEndLoc());
          Sources[0] = std::move(Deref);
        }
      }
    }
  }
}

void ActionExtract::VisitDeclRefExpr(DeclRefExpr *DRE) {
  auto DREType = DRE->getType();
  if (op == LHS) {
    Dest = std::make_unique<Path>(DRE->getDecl()->getName().str(),
                                  DREType, DRE->getLocation());
    if (isArrow) {
      QualType PT;
      if (DREType->isArrayType()) {
        PT = DREType;
      } else {
        PT = DREType->getPointeeType();
      }
      Dest = std::make_unique<Path>(std::move(Dest), "*",
                                    PT,
                                    DRE->getLocation());
    }
    if (IsTrackedType(DREType)) {
      RNL = rc.getRegionName(DRE->getDecl());
    }
  } else if (op == RHS) {
    Src = std::make_unique<Path>(DRE->getDecl()->getName().str(),
                                 DREType, DRE->getLocation());
    // Decl of DeclRefExpr is for reborrow constraints.
    if (DREType.isBorrowQualified()) {
      Src->setDecl(DRE->getDecl());
    } else if (IsTrackedType(DREType)) {
      Src->setDecl(DRE->getDecl());
      D = DRE->getDecl();
    }
    if (Kind == Action::Assign && IsTrackedType(DREType)) {
      RNR = rc.getRegionName(DRE->getDecl());
    }
    if (isArrow) {
      QualType PT;
      if (DREType->isArrayType()) {
        PT = DREType;
      } else {
        PT = DREType->getPointeeType();
      }
      Src = std::make_unique<Path>(std::move(Src), "*",
                                   PT,
                                   DRE->getLocation());
    }
    if (pathDepth == 0)
      Sources.emplace_back(std::move(Src));
  }
}

void ActionExtract::VisitDeclStmt(DeclStmt *DS) {
  // Note: The construction of CFG ensures that there is only one VarDecl in
  // the DeclStmt.
  for (Decl *D : DS->decls()) {
    if (VarDecl *VD = dyn_cast<VarDecl>(D)) {
      if ((VD->getType()->isStructureType() || VD->getType()->isArrayType()) &&
          IsTrackedType(VD->getType()) &&
          VD->hasInit() &&
          isa<InitListExpr, CompoundLiteralExpr>(VD->getInit())) {
        BuildOnGet = false;
        Dest = std::make_unique<Path>(VD->getName().str(), VD->getType(),
                                      VD->getLocation());
        RNL = rc.getRegionName(VD);
        Visit(VD->getInit());
      } else {
        Kind = Action::Assign;
        Dest = std::make_unique<Path>(VD->getName().str(), VD->getType(),
                                      VD->getLocation());
        if (IsTrackedType(VD->getType()))
          RNL = rc.getRegionName(VD);
        if (VD->hasInit()) {
          Sources.clear();
          op = RHS;
          Visit(VD->getInit());
        }
        // Handle cases like `int *borrow p = (int *borrow)NULL` and
        // `int *borrow p = (int *borrow)q`.
        if (RNL.isInvalid() || RNR.isInvalid() || Sources.empty())
          Kind = Action::Init;
      }
    }
  }
}

void ActionExtract::VisitInitListExpr(InitListExpr *ILE) {
  if (const RecordType *RT =
          dyn_cast<RecordType>(ILE->getType().getCanonicalType())) {
    if (IsTrackedType(ILE->getType())) {
      // Handle struct/union initialization with tracked fields
      Kind = Action::Noop;
      RegionName RN = RNL;
      RegionName CurRN;
      std::unique_ptr<Path> Base = std::make_unique<Path>(*Dest);
      unsigned Index = 0;
      for (FieldDecl *Field : RT->getDecl()->fields()) {
        Kind = Action::Assign;
        std::unique_ptr<Path> FieldName = std::make_unique<Path>(*Base);
        FieldName =
            std::make_unique<Path>(std::move(FieldName), Field->getName().str(),
                                   Field->getType(), ILE->getBeginLoc());
        Dest = std::move(FieldName);
        if (IsTrackedType(Field->getType()))
          CurRN = RN;
        RNL = CurRN;
        op = RHS;
        Visit(ILE->getInit(Index));
        if (RNL.isInvalid() || RNR.isInvalid() || Sources.empty())
          Kind = Action::Init;
        if (Dest)
          BuildAction();
        ++Index;
      }
      return;
    }
  }

  if (ILE->getType()->isArrayType() && IsTrackedType(ILE->getType())) {
    // Handle array initialization with borrow-qualified elements
    Kind = Action::Noop;
    RegionName RN = RNL;
    RegionName CurRN;
    std::unique_ptr<Path> Base = std::make_unique<Path>(*Dest);
    const ArrayType *AT = ILE->getType()->getAsArrayTypeUnsafe();
    QualType ElementType = AT->getElementType();
    unsigned Index = 0;
    for (Expr *Init : ILE->inits()) {
      Kind = Action::Assign;
      std::unique_ptr<Path> ArrayElem = std::make_unique<Path>(*Base);
      ArrayElem = std::make_unique<Path>(std::move(ArrayElem),
                                         "[" + std::to_string(Index) + "]",
                                         ElementType, ILE->getBeginLoc());
      Dest = std::move(ArrayElem);
      if (IsTrackedType(ElementType))
        CurRN = RN;
      RNL = CurRN;
      op = RHS;
      Visit(Init);
      if (RNL.isInvalid() || RNR.isInvalid() || Sources.empty())
        Kind = Action::Init;
      if (Dest)
        BuildAction();
      ++Index;
    }
  } else {
    for (Expr *Init : ILE->inits()) {
      Visit(Init);
    }
  }
}

void ActionExtract::VisitMemberExpr(MemberExpr *ME) {
  if (op == LHS) {
    llvm::SaveAndRestore<bool> save_is_arrow(isArrow);
    isArrow = ME->isArrow();
    Visit(ME->getBase());
    std::unique_ptr<Path> Member = std::make_unique<Path>(
        std::move(Dest), ME->getMemberNameInfo().getAsString(), ME->getType(),
        ME->getMemberLoc());
    if (save_is_arrow.get()) {
      Member = std::make_unique<Path>(std::move(Member), "*",
                                      ME->getType()->getPointeeType(),
                                      ME->getMemberLoc());
    }
    Dest = std::move(Member);
  } else if (op == RHS) {
    ++pathDepth;
    llvm::SaveAndRestore<bool> save_is_arrow(isArrow);
    isArrow = ME->isArrow();
    Visit(ME->getBase());
    // Early return when `Src` is nullptr, which is a special handling for
    // member offset calculation pattern like:
    // \code
    // #define OFFSET_OF_START (unsigned int *)0x1000
    // (((unsigned int *)&((type *)OFFSET_OF_START)->member) - OFFSET_OF_START)
    // \endcode
    if (!Src) {
      --pathDepth;
      return;
    }
    std::unique_ptr<Path> Member = std::make_unique<Path>(
        std::move(Src), ME->getMemberNameInfo().getAsString(), ME->getType(),
        ME->getMemberLoc());
    if (ME->getType().isBorrowQualified()) {
      Member->setDecl(D);
    }
    if (save_is_arrow.get()) {
      Member = std::make_unique<Path>(std::move(Member), "*",
                                      ME->getType()->getPointeeType(),
                                      ME->getMemberLoc());
    }
    Src = std::move(Member);
    --pathDepth;
    if (pathDepth == 0)
      Sources.emplace_back(std::move(Src));
  }
}

void ActionExtract::VisitReturnStmt(ReturnStmt *RS) {
  if (!RS->getRetValue()) {
    return;
  }
  if (!IsTrackedType(RS->getRetValue()->getType())) {
    Kind = Action::Use;
    op = RHS;
    Visit(RS->getRetValue());
    return;
  }
  Kind = Action::Assign;
  Dest = std::make_unique<Path>("__ret", RS->getRetValue()->getType(),
                                RS->getReturnLoc());
  RNL = RegionName::CreateFree();
  op = RHS;
  Visit(RS->getRetValue());
  if (RNR.isInvalid())
    Kind = Action::Init;
}

void ActionExtract::VisitStmt(Stmt *S) {
  for (auto *C : S->children()) {
    if (C)
      Visit(C);
  }
}

void ActionExtract::VisitUnaryAddrConst(UnaryOperator *UO) {
  RNR = rc.getRegionName(UO);
  BK = borrow::BorrowKind::Shared;
  Kind = Action::Borrow;
  registerGuard(UO->getSubExpr(), RNR);
  Visit(UO->getSubExpr());
}

void ActionExtract::VisitUnaryAddrConstDeref(UnaryOperator *UO) {
  RNR = rc.getRegionName(UO);
  BK = borrow::BorrowKind::Shared;
  Kind = Action::Borrow;
  registerGuardPt(UO->getSubExpr(), RNR);
  Visit(UO->getSubExpr());
  if (Sources.empty()) {
    Kind = Action::Init;
    return;
  }
  if (Sources[0]->ty->isPointerType()) {
    std::unique_ptr<Path> Deref =
        std::make_unique<Path>(std::move(Sources[0]), "*",
                               UO->getType()->getPointeeType(), UO->getEndLoc());
    Sources[0] = std::move(Deref);
  }
}

void ActionExtract::VisitUnaryAddrMut(UnaryOperator *UO) {
  RNR = rc.getRegionName(UO);
  BK = borrow::BorrowKind::Mut;
  Kind = Action::Borrow;
  registerGuard(UO->getSubExpr(), RNR);
  Visit(UO->getSubExpr());
}

void ActionExtract::VisitUnaryAddrMutDeref(UnaryOperator *UO) {
  RNR = rc.getRegionName(UO);
  BK = borrow::BorrowKind::Mut;
  Kind = Action::Borrow;
  registerGuardPt(UO->getSubExpr(), RNR);
  Visit(UO->getSubExpr());
  if (Sources.empty()) {
    Kind = Action::Init;
    return;
  }
  // Note that in some cases such as `&mut *&p`, there is no need to add
  // dereference, as it allows for more accurate analysis.
  if (Sources[0]->ty->isPointerType()) {
    std::unique_ptr<Path> Deref =
        std::make_unique<Path>(std::move(Sources[0]), "*",
                               UO->getType()->getPointeeType(), UO->getEndLoc());
    Sources[0] = std::move(Deref);
  }
}

void ActionExtract::VisitArraySubscriptExprOrUnaryDeref(Expr *E, Expr *SubExpr) {
  if (Kind == Action::Noop) {
    Kind = Action::Use;
    op = RHS;
  }
  QualType Type = E->getType();
  if (op == LHS) {
    Visit(SubExpr);
    std::unique_ptr<Path> Deref = std::make_unique<Path>(
        std::move(Dest), "*", Type, E->getBeginLoc());
    Dest = std::move(Deref);
  } else if (op == RHS) {
    ++pathDepth;
    Visit(SubExpr);
    --pathDepth;
    if (!Src)
      return;
    bool DontAddDeref = false;
    if (UnaryOperator *Sub =
            dyn_cast<UnaryOperator>(SubExpr->IgnoreParenImpCasts())) {
      if (Sub->getOpcode() == UO_AddrOf) {
        DontAddDeref = true;
      }
    }
    if (!DontAddDeref) {
      std::unique_ptr<Path> Deref = std::make_unique<Path>(
          std::move(Src), "*", Type, E->getBeginLoc());
      Src = std::move(Deref);
    }
    if (pathDepth == 0)
      Sources.emplace_back(std::move(Src));
  }
}

void ActionExtract::VisitUnaryDeref(UnaryOperator *UO) {
  VisitArraySubscriptExprOrUnaryDeref(UO, UO->getSubExpr());
}

// Skip visiting UE's children to avoid treating them as accesses.
// For example, `sizeof(x)` is not an access to `x`.
void ActionExtract::VisitUnaryExprOrTypeTraitExpr(
    UnaryExprOrTypeTraitExpr *UE) {
  return;
}

void ActionExtract::VisitUnaryPostDec(UnaryOperator *UO) {
  VisitIncrementDecrementOp(UO);
}

void ActionExtract::VisitUnaryPostInc(UnaryOperator *UO) {
  VisitIncrementDecrementOp(UO);
}

void ActionExtract::VisitUnaryPreDec(UnaryOperator *UO) {
  VisitIncrementDecrementOp(UO);
}

void ActionExtract::VisitUnaryPreInc(UnaryOperator *UO) {
  VisitIncrementDecrementOp(UO);
} 

//===----------------------------------------------------------------------===//
//                         Operations on RegionName
//===----------------------------------------------------------------------===//

unsigned RegionName::Cnt = 0;

//===----------------------------------------------------------------------===//
//                            Achors for Actions
//===----------------------------------------------------------------------===//

void Action::anchor() {}
void ActionNoop::anchor() {}
void ActionInit::anchor() {}
void ActionBorrow::anchor() {}
void ActionAssign::anchor() {}
void ActionUse::anchor() {}
void ActionStorageDead::anchor() {}

//===----------------------------------------------------------------------===//
//                       Query functions on Environment
//===----------------------------------------------------------------------===//

/// Given a point, returns the set of all its successor points in the CFG.
llvm::SmallVector<Point> Environment::SuccessorPoints(Point point) const {
  llvm::SmallVector<Point> Succs;

  const CFGBlock *block = *(cfg.nodes_begin() + point.blockID);
  if (point.index != block->size()) {
    Succs.push_back(Point(point.blockID, point.index + 1));
  } else {
    llvm::DenseSet<const CFGBlock *> succs(block->succ_begin(),
                                           block->succ_end());
    bool changed = true;
    while (changed) {
      changed = false;
      size_t oldSize = succs.size();
      // Note: to avoid iterator invalidation
      llvm::DenseSet<const CFGBlock *> newBlocks;
      for (const CFGBlock *succ : succs) {
        if (succ && succ->empty()) {
          newBlocks.insert(succ->succ_begin(), succ->succ_end());
        }
      }
      succs.insert(newBlocks.begin(), newBlocks.end());
      if (succs.size() != oldSize)
        changed = true;
    }
    for (const CFGBlock *succ : succs) {
      if (succ && !succ->empty())
        Succs.push_back(Point(succ->BlockID, 1));
    }
  }

  return Succs;
}

//===----------------------------------------------------------------------===//
//             Operation functions on InferenceContext and DFS
//===----------------------------------------------------------------------===//

void InferenceContext::AddLivePoint(RegionVariable RV, Point P) {
#if DEBUG_PRINT
  llvm::outs() << "AddLivePoint: " << RV.print() << " @ " << P.print() << '\n';
#endif
  VarDefinition &definition = definitions[RV.index];
  if (definition.value.AddPoint(P)) {
    if (definition.capped) {
      llvm_unreachable("Free region should not grow anymore!");
    }
  }
}

/// Inference algorithm, which is implemented based on fixed-point iteration.
///
/// During fixed-point iteration, the algorithm solves inference constraints
/// and updates the regions of region variables.
void InferenceContext::Solve(const Environment &env) {
  bool changed = true;
  DFS dfs(env);
  while (changed) {
    changed = false;

    for (Constraint &constraint : constraints) {
      const Region &Sup = definitions[constraint.sup.index].value;
      VarDefinition &SubDef = definitions[constraint.sub.index];
#if DEBUG_PRINT
      llvm::outs() << "constraint: " << constraint.print();
      llvm::outs() << "  sup (before): " << Sup.print() << '\n';
      llvm::outs() << "  sub (before): " << SubDef.value.print() << '\n';
#endif

      // DFS from the start point of constraint.
      if (dfs.Copy(Sup, SubDef.value, constraint.point)) {
        changed = true;

        if (SubDef.capped) {
          llvm_unreachable("Free region should not grow anymore!");
        }
      }

#if DEBUG_PRINT
      llvm::outs() << "  sub (after) : " << SubDef.value.print() << '\n';
      llvm::outs() << "  changed     : " << (changed ? "true" : "false")
                   << '\n';
#endif
    }
#if DEBUG_PRINT
    llvm::outs() << '\n';
#endif
  }
}

/// Update `To` using `From`， starting DFS from `StartPoint` until the visited
/// is not in `From` or has already been visited.
bool DFS::Copy(const Region &From, Region &To, Point StartPoint) {
  bool changed = false;

  stack.clear();
  visited.clear();

  stack.push_back(StartPoint);
  while (!stack.empty()) {
    Point p = stack.back();
    stack.pop_back();

#if DEBUG_PRINT
    llvm::outs() << "    dfs: p=" << p.print() << '\n';
#endif

    if (!From.MayContain(p)) {
#if DEBUG_PRINT
      llvm::outs() << "      not in From-Region\n";
#endif
      continue;
    }

    if (!visited.insert(p).second) {
#if DEBUG_PRINT
      llvm::outs() << "      already visited\n";
#endif
      continue;
    }

    changed |= To.AddPoint(p);

    llvm::SmallVector<Point> SuccessorPoints = env.SuccessorPoints(p);
    if (SuccessorPoints.empty()) {
      Point endPoint(Point::EndBlockID, Point::EndIndex);
      if (From.MayContain(endPoint)) {
        changed |= To.AddPoint(endPoint);
      }
    } else {
      stack.insert(stack.end(), SuccessorPoints.begin(), SuccessorPoints.end());
    }
  }

  return changed;
}

//===----------------------------------------------------------------------===//
//                           Liveness computations
//===----------------------------------------------------------------------===//

/// Iterates until a fixed point, computing live variables on the entry of each
/// basic block.
///
/// Note that an empty callback is sufficient when computing liveness.
void Liveness::Compute() {
  LivenessFact fact;
  bool changed = true;
  while (changed) {
    changed = false;

    for (const CFGBlock *B : env.cfg.const_nodes()) {
      SimulateBlock(fact, B,
                    [](auto _p, auto _a, auto _s, auto _v, auto _l) {});
      changed |= SetFrom(liveness[B], fact);
    }
  }
}

template <typename CB>
void Liveness::SimulateBlock(LivenessFact &fact, const CFGBlock *Block,
                             CB callback) {
  fact.clear();

  // Everything live in a successor is live at the exit of the block.
  for (auto succ : Block->succs()) {
    if (succ)
      SetFrom(fact, liveness[succ]);
  }

  // Walk backwards through the actions.
  for (CFGBlock::const_reverse_iterator it = Block->rbegin(),
                                        ei = Block->rend();
       it != ei; ++it) {
    const CFGElement &elem = *it;
    const Stmt *S = nullptr;
    const VarDecl *LifetimeEndsVD = nullptr;
    SourceLocation LifetimeEndsLoc;

    if (elem.getAs<CFGStmt>()) {
      S = elem.castAs<CFGStmt>().getStmt();
      // Get the def-use information of a given statement.
      DefUse DU(const_cast<Stmt *>(S));
      const llvm::SmallVector<VarDecl *> &defs = DU.getDefs();
      const llvm::SmallVector<VarDecl *> &uses = DU.getUses();

      // Anything we write to is no longer live.
      for (VarDecl *def : defs) {
        Kill(fact, def);
      }

      // Any variables we read from, we make live.
      for (VarDecl *use : uses) {
        Gen(fact, use);
      }
    }

    // There is no need to handle CFGLifetimeEnds when calculating liveness,
    // while it's necessary to handle CFGLifetimeEnds when populating inference,
    // so we need to get the `LifetimeEndsVD` and `LifetimeEndsLoc` here.
    if (elem.getAs<CFGLifetimeEnds>()) {
      LifetimeEndsVD = elem.castAs<CFGLifetimeEnds>().getVarDecl();
      LifetimeEndsLoc =
          elem.castAs<CFGLifetimeEnds>().getTriggerStmt()->getEndLoc();
    }

    Point point(Block->getBlockID(), std::distance(it, ei));

    callback(point, S, fact, LifetimeEndsVD, LifetimeEndsLoc);
  }
}

/// Invokes callback once for each statement with:
///   a. the point of the statement;
///   b. the statement itself;
///   c. the set of live variables on entry to the statement.
///
/// Note that all constraints will be generated after the walk.
template <typename CB> void Liveness::Walk(CB callback) {
  LivenessFact fact;

  for (const CFGBlock *B : env.cfg.const_nodes()) {
    SimulateBlock(fact, B, callback);
  }
}

/// Given a LivenessFact, return the corresponding set of RegionName based on
/// the type of the variables.
///
/// Only variables of borrowed qualified type or structure type with borrowed
/// qualifed field has corresponding RegionName.
std::set<RegionName> Liveness::LiveRegions(const LivenessFact &liveFact) {
  std::set<RegionName> set;
  for (VarDecl *VD : liveFact) {
    if (IsTrackedType(VD->getType())) {
      set.insert(rc.getRegionName(VD));
    }
  }
  return set;
}

//===----------------------------------------------------------------------===//
//                         LoansInScope computations
//===----------------------------------------------------------------------===//

LoansInScope::LoansInScope(const Environment &env, const RegionCheck &rc)
    : env(env), rc(rc) {
  // Collect the full set of loans, including explicit loans created with
  // `&const` and `&mut` expressions, as well as implicit loans created when
  // using variables of borrow qualified types.
  for (const CFGBlock *Block : env.cfg.const_reverse_nodes()) {
    for (CFGBlock::const_iterator it = Block->begin(), ei = Block->end();
         it != ei; ++it) {
      Point point(Block->getBlockID(), std::distance(Block->begin(), it) + 1);
      if (rc.getActionMap().find(point) != rc.getActionMap().end()) {
        const auto &actions = rc.getActionMap().at(point);
        for (const std::unique_ptr<Action> &action : actions) {
          if (action->getKind() == Action::ActionKind::Borrow) {
            const ActionBorrow *AB = dyn_cast<ActionBorrow>(action.get());
            const Region &region = rc.getRegion(AB->RNR);
            loans.push_back(Loan(point, AB->Source, AB->BK, region));
          } else if (action->getKind() == Action::ActionKind::Assign) {
            const ActionAssign *AA = dyn_cast<ActionAssign>(action.get());
            const Region &region = rc.getRegion(AA->DerefRN);
            for (const std::unique_ptr<Path> &DerefSource : AA->DerefSources) {
              borrow::BorrowKind BK = DerefSource->base->ty.isConstBorrow()
                                          ? BorrowKind::Shared
                                          : BorrowKind::Mut;
              loans.push_back(Loan(point, DerefSource, BK, region));
            }
          } else if (action->getKind() == Action::ActionKind::Use) {
            const ActionUse *AU = dyn_cast<ActionUse>(action.get());
            const Region &region = rc.getEmptyRegion();
            for (const std::unique_ptr<Path> &DerefSource : AU->DerefSources) {
              borrow::BorrowKind BK = DerefSource->base->ty.isConstBorrow()
                                          ? BorrowKind::Shared
                                          : BorrowKind::Mut;
              loans.push_back(Loan(point, DerefSource, BK, region));
            }
          } else if (action->getKind() == Action::ActionKind::Init) {
            const ActionInit *AI = dyn_cast<ActionInit>(action.get());
            const Region &region = rc.getEmptyRegion();
            for (const std::unique_ptr<Path> &DerefSource : AI->DerefSources) {
              borrow::BorrowKind BK = DerefSource->base->ty.isConstBorrow()
                                          ? BorrowKind::Shared
                                          : BorrowKind::Mut;
              loans.push_back(Loan(point, DerefSource, BK, region));
            }
          }
        }
      }
    }
  }

#if DEBUG_PRINT
  llvm::outs() << "loans: [\n";
  for (const Loan &loan : loans) {
    llvm::outs() << loan.print() << ",\n";
  }
  llvm::outs() << "]\n";
#endif

  // Make a convenient hash map for getting the index of a loan based on where
  // it appears.
  for (const auto &IndexedLoan : llvm::enumerate(loans)) {
    loansByPoint[IndexedLoan.value().point].push_back(IndexedLoan.index());
  }

  // Iterates until a fixed point.
  Compute();
}

llvm::SmallVector<unsigned>
LoansInScope::LoansKilledByWriteTo(const Path *path) const {
  llvm::SmallVector<unsigned> loanIndexes;

  // When an assignment like `a.b.c = ...` occurs, we kill all
  // the loans for `a.b.c` or some subpath like `a.b.c.d`, since
  // the path no longer evaluates to the same thing.
  for (const auto &IndexedLoan : llvm::enumerate(loans)) {
    for (const Path *p : IndexedLoan.value().path->prefixes()) {
      if (p->to_string() == path->to_string()) {
        loanIndexes.push_back(IndexedLoan.index());
      }
    }
  }

  return loanIndexes;
}

template <typename CB>
void LoansInScope::SimulateBlock(LoansFact &fact, const CFGBlock *Block,
                                 CB callback) {
  fact.clear();

  // Everything live at end of a pred is live at the entry of the block.
  for (auto pred : Block->preds()) {
    SetFrom(fact, loansInScopeAfterBlock[pred]);
  }

  // Walk forwards through the actions on by one.
  for (CFGBlock::const_iterator it = Block->begin(), ei = Block->end();
       it != ei; ++it) {
    const CFGElement &elem = *it;
    const Stmt *S = nullptr;

    if (elem.getAs<CFGStmt>())
      S = elem.castAs<CFGStmt>().getStmt();

    Point point(Block->getBlockID(), std::distance(Block->begin(), it) + 1);

    // kill any loans where `point` is not in their region
    for (unsigned loanIndex : LoansNotInScopeAt(point)) {
      Kill(fact, loanIndex);
    }

    // callback at start of the action
    callback(point, S, fact);

    // bring the loan into scope after the borrow
    if (loansByPoint.find(point) != loansByPoint.end()) {
      Gen(fact, loansByPoint[point]);
    }

    // Figure out which path is overwritten by this action; this may cancel out
    // some loans.
    if (S) {
      const auto &actions = rc.getActionMap().at(point);
      for (const std::unique_ptr<Action> &action : actions) {
        llvm::Optional<const Path *> overwritten = action->OverWrites();
        if (overwritten.hasValue()) {
          const Path *overwrittenPath = overwritten.getValue();
          for (unsigned loanIndex : LoansKilledByWriteTo(overwrittenPath)) {
            Kill(fact, loanIndex);
          }
        }
      }
    }
  }
}

/// Iterates until a fixed point, computing the loans in scope after each block
/// terminates.
void LoansInScope::Compute() {
  LoansFact fact;
  bool changed = true;
  while (changed) {
    changed = false;

    for (const CFGBlock *B : env.cfg.const_reverse_nodes()) {
      SimulateBlock(fact, B, [](auto _p, auto _a, auto _s) {});
      changed |= SetFrom(loansInScopeAfterBlock[B], fact);
    }
  }
}

/// Invoke `callback` with the loans in scope at each point.
template <typename CB> void LoansInScope::Walk(CB callback) {
  llvm::SmallVector<Loan> loans;
  LoansFact fact;

  for (const CFGBlock *B : env.cfg.const_reverse_nodes()) {
    SimulateBlock(fact, B, [&](Point point, const Stmt *S, LoansFact &fact) {
      // Convert from the LoansFact into a vector of loans.
      loans.clear();
      for (const auto &IndexedLoan : llvm::enumerate(this->loans)) {
        if (fact.find(IndexedLoan.index()) != fact.end())
          loans.push_back(IndexedLoan.value());
      }

      // Invoke the callback, check actions at each point according to `loans`.
      callback(point, S, loans);
    });
  }
}

//===----------------------------------------------------------------------===//
//                      Check functions on BorrowCheck
//===----------------------------------------------------------------------===//

void BorrowCheck::CheckAction(const std::unique_ptr<Action> &action) {
  IsBorrow = false;
#if DEBUG_PRINT
  llvm::outs() << "CheckAction(" << action->print() << ") at " << point.print()
               << '\n';
#endif
  switch (action->getKind()) {
  case Action::Assign: {
    const ActionAssign *AA = llvm::cast<ActionAssign>(action.get());
    CheckShallowWrite(AA->Dest);
    CheckRead(AA->Source);
    for (const std::unique_ptr<Path> &Deref : AA->DerefSources) {
      if (Deref->base->ty.isConstBorrow()) {
        CheckRead(Deref);
      } else {
        CheckMutBorrow(Deref);
      }
    }
    break;
  }
  case Action::Borrow: {
    const ActionBorrow *AB = llvm::cast<ActionBorrow>(action.get());
    CheckShallowWrite(AB->Dest);
    IsBorrow = true;
    if (AB->BK == BorrowKind::Shared) {
      CheckRead(AB->Source);
    } else {
      CheckMutBorrow(AB->Source);
    }
    break;
  }
  case Action::Init: {
    const ActionInit *AI = llvm::cast<ActionInit>(action.get());
    CheckShallowWrite(AI->Dest);
    for (const std::unique_ptr<Path> &Source : AI->Sources) {
      if (Source->ty.isOwnedQualified() || Source->ty->isMoveSemanticType()) {
        CheckMove(Source);
      } else {
        CheckRead(Source);
      }
    }
    for (const std::unique_ptr<Path> &Deref : AI->DerefSources) {
      if (Deref->base->ty.isConstBorrow()) {
        CheckRead(Deref);
      } else {
        CheckMutBorrow(Deref);
      }
    }
    break;
  }
  case Action::StorageDead: {
    const ActionStorageDead *ASD = llvm::cast<ActionStorageDead>(action.get());
    CheckStorageDead(ASD->Var);
    break;
  }
  case Action::Use: {
    const ActionUse *AU = llvm::cast<ActionUse>(action.get());
    for (const std::unique_ptr<Path> &Use : AU->Uses) {
      if (Use->ty.isOwnedQualified() || Use->ty->isMoveSemanticType()) {
        CheckMove(Use);
      } else {
        CheckRead(Use);
      }
    }
    for (const std::unique_ptr<Path> &Deref : AU->DerefSources) {
      if (Deref->base->ty.isConstBorrow()) {
        CheckRead(Deref);
      } else {
        CheckMutBorrow(Deref);
      }
    }
    break;
  }
  default:
    break;
  }
}

void BorrowCheck::CheckBorrows(Depth depth, Mode accessMode,
                               const std::unique_ptr<Path> &path) {
  llvm::SmallVector<const Loan *> loans;
  switch (depth) {
  case Depth::Shallow:
    loans = FindLoansThatFreeze(path);
    break;
  case Depth::Deep:
    loans = FindLoansThatIntersect(path);
    break;
  default:
    break;
  }

  for (const Loan *loan : loans) {
    switch (accessMode) {
    case Mode::Read: {
      switch (loan->kind) {
      case BorrowKind::Shared:
        /* Ok */
        break;
      case BorrowKind::Mut: {
        if (IsBorrow) {
          reporter.emitDiag(BorrowDiagKind::ForImmutWhenMut, path->Location,
                            path.get(), loan->path->Location);
        } else {
          reporter.emitDiag(BorrowDiagKind::ForRead, path->Location, path.get(),
                            loan->path->Location, loan->path.get());
        }
        return;
      }
      default:
        break;
      }
      break;
    }
    case Mode::Write: {
      if (depth == Depth::Shallow) {
        reporter.emitDiag(BorrowDiagKind::ForWrite, path->Location, path.get(),
                          loan->path->Location);
      } else {
        if (loan->kind == BorrowKind::Mut) {
          reporter.emitDiag(BorrowDiagKind::ForMultiMut, path->Location,
                            path.get(), loan->path->Location);
        } else {
          reporter.emitDiag(BorrowDiagKind::ForMutWhenImmut, path->Location,
                            path.get(), loan->path->Location);
        }
      }
      return;
    }
    default:
      break;
    }
  }
}

/// Cannot move from a path `p` if:
/// - `p` is borrowed;
/// - some subpath `p.foo` is borrowed;
/// - some prefix of `p` is borrowed.
///
/// Note that it is stricter than both write and storage dead. In particular,
/// you can write to a variable `x` that contains an `&mut` value when `*x` is
/// borrowed, but you cannot move `x`. This is because moving it would make the
/// `&mut` variable in the new location, but writing (and storage dead) both
/// kill it forever.
void BorrowCheck::CheckMove(const std::unique_ptr<Path> &path) {
  for (const Loan *loan : FindLoansThatIntersect(path)) {
    reporter.emitDiag(BorrowDiagKind::ForMove, path->Location, path.get(),
                      loan->path->Location, loan->path.get());
  }
}

/// `&mut x` may mutate `x`, but it can also *read* from `x`, and mutate things
/// reachable from `x`.
void BorrowCheck::CheckMutBorrow(const std::unique_ptr<Path> &path) {
  CheckBorrows(Depth::Deep, Mode::Write, path);
}

/// `use(x)` may access `x` and (by going through the produced value) anything
/// reachable from `x`.
void BorrowCheck::CheckRead(const std::unique_ptr<Path> &path) {
  CheckBorrows(Depth::Deep, Mode::Read, path);
}

/// `x = ...` overwrites `x` (without reading it) and prevents any further
/// reads from that path.
void BorrowCheck::CheckShallowWrite(const std::unique_ptr<Path> &path) {
  CheckBorrows(Depth::Shallow, Mode::Write, path);
}

/// Cannot free a local variable `var` if:
/// -data interior to `var` is borrowed.
///
/// In particular, having something like `*var` borrowed is ok.
void BorrowCheck::CheckStorageDead(const std::unique_ptr<Path> &path) {
  for (const Loan *loan : FindLoansThatFreeze(path)) {
    reporter.emitDiag(BorrowDiagKind::ForStorageDead, path->Location,
                      loan->path.get(), loan->path->Location);
  }
}

/// Helper for `CheckWrite` and `CheckStorageDead`.
///
/// Finds if there is a loan that "freezes" the given path -- that is, a
/// loan that would make modifying the `path` (or freeing it) illegal.
/// This is slightly more permissive than the rules around move and reads,
/// precisely because overwriting or freeing `path` makes the previous value
/// unavailable from that point on.
llvm::SmallVector<const Loan *>
BorrowCheck::FindLoansThatFreeze(const std::unique_ptr<Path> &path) {
  llvm::SmallVector<const Loan *> loans;
  llvm::SmallVector<const Path *> pathPrefixes = path->prefixes();
  for (const Loan &loan : this->loans) {
    bool NeedToInsert = false;
    llvm::SmallVector<const Path *> frozenPaths = FrozenByBorrowOf(loan.path);
    // If you have borrowed `a.b`, this prevents writes to `a` or `a.b`:
    for (const Path *frozen : frozenPaths) {
      if (frozen->to_string() == path.get()->to_string()) {
        NeedToInsert = true;
        break;
      }
    }
    // If you have borrowed `a.b`, this prevents writes to `a.b.c`:
    for (const Path *prefix : pathPrefixes) {
      if (prefix->to_string() == loan.path->to_string()) {
        NeedToInsert = true;
        break;
      }
    }
    if (NeedToInsert) {
      loans.push_back(&loan);
    }
  }
  return loans;
}

/// A loan L *intersects* a path P if either:
///
/// - the loan is for the path P; or,
/// - the path P can be extended to reach the data in the loan; or,
/// - the loan path can be extended to reach the data in P.
///
/// So, for example, if the path P is `a.b.c`, then:
///
/// - a loan of `a.b.c` intersects P;
/// - a loan of `a.b.c.d` intersects P, because (e.g.) after reading P
///   you have also read `a.b.c.d`;
/// - a loan of `a.b` intersects P, because you can use the
///   reference to access the data at P.
llvm::SmallVector<const Loan *>
BorrowCheck::FindLoansThatIntersect(const std::unique_ptr<Path> &path) {
  llvm::SmallVector<const Loan *> loans;
  llvm::SmallVector<const Path *> pathPrefixes = path->prefixes();
  for (const Loan &loan : this->loans) {
    bool NeedToInsert = false;
    // Accessing `a.b.c` intersects a loan of `a.b.c`, `a.b` and `a`.
    for (const Path *prefix : pathPrefixes) {
      if (prefix->to_string() == loan.path->to_string()) {
        NeedToInsert = true;
        break;
      }
    }
    /// Accessing `a.b.c` also intersects a loan of `a.b.c.d`.
    for (const Path *prefix : loan.path->supportingPrefixes()) {
      if (prefix->to_string() == path->to_string()) {
        NeedToInsert = true;
        break;
      }
    }
    if (NeedToInsert) {
      loans.push_back(&loan);
    }
  }
  return loans;
}

/// If `path` is mutably borrowed, returns a vector of paths which -- if
/// moved or if the storage went away -- would invalidate this
/// reference.
llvm::SmallVector<const Path *>
BorrowCheck::FrozenByBorrowOf(const std::unique_ptr<Path> &path) {
  llvm::SmallVector<const Path *> paths;
  const Path *curPath = path.get();
  while (true) {
    paths.push_back(curPath);
    switch (curPath->type) {
    case Path::PathType::Var: {
      return paths;
    }
    case Path::PathType::Extension: {
      const Path *basePath = curPath->base.get();
      // If you borrowed `*r`, writing to `r` does not actually affect the
      // memory at `*r`, so we can stop iterating backwards now.
      if (basePath->ty->isPointerType() && !basePath->ty.isOwnedQualified()) {
        return paths;
      }
      // If you have borrowed `a.b`, then writing to `a` would overwrite `a.b`,
      // which is disallowed. Besides, for owned pointer `p`, if you have
      // borrowed `*p`, then writing to `p` would overwrite `*p`, which is also
      // disallowed.
      curPath = basePath;
      break;
    }
    default:
      break;
    }
  }
  return paths;
}

//===----------------------------------------------------------------------===//
//               Operation and query functions on RegionCheck
//===----------------------------------------------------------------------===//

void RegionCheck::PopulateInference(Liveness &liveness) {
  // Process free region for function parameters.
  PreprocessForParamAndReturn();

  // Walk statements to generate liveness constraints, subtyping constraints
  // and reborrow constraints.
  liveness.Walk([&, this](Point point, const Stmt *S,
                          llvm::DenseSet<VarDecl *> liveOnEntry,
                          const VarDecl *VD,
                          SourceLocation LifetimeEndsLoc) -> void {
    // To start, find every variable `x` that is live. All regions in the type
    // of `x` must include `point`.
    std::set<RegionName> liveRegionsOnEntry = liveness.LiveRegions(liveOnEntry);
    for (RegionName Name : liveRegionsOnEntry) {
      RegionVariable RV = getRegionVariable(Name);
      infer.AddLivePoint(RV, point);
    }

    // Skip CFGScopeBegin nodes.
    if (!S && !VD)
      return;

    // Note: Since the last statement of the CFG basic block may be a
    // borrow/reborrow statement, the set of successor points needs to be
    // calculated here.
    llvm::SmallVector<Point> SuccPoints = env.SuccessorPoints(point);

    // Next, walk the actions and establish any additional constraints that may
    // arise from subtyping.
    ActionExtract AE(const_cast<Stmt *>(S), VD, LifetimeEndsLoc, *this);
    actionMap[point] = AE.GetAction();
    const auto &actions = actionMap[point];
    for (const std::unique_ptr<Action> &action : actions) {
#if DEBUG_PRINT
      llvm::outs() << point.print() << ": " << action->print() << '\n';
#endif
      switch (action->getKind()) {
      case Action::Borrow: {
        const ActionBorrow *AB = llvm::dyn_cast<ActionBorrow>(action.get());
        for (Point SuccPoint : SuccPoints) {
          RelateRegions(SuccPoint, AB->RNR, AB->RNL);
          EnsureBorrowSource(SuccPoint, AB->RNR, AB->Source);
        }
        break;
      }
      case Action::Assign: {
        const ActionAssign *AA = llvm::dyn_cast<ActionAssign>(action.get());
        // Note: manually add DerefRN to regionMap.
        getRegionVariable(AA->DerefRN);
        for (Point SuccPoint : SuccPoints) {
          RelateRegions(SuccPoint, AA->DerefRN, AA->RNL);
          RelateRegions(SuccPoint, AA->RNR, AA->DerefRN);
        }
        break;
      }
      default:
        break;
      }
    }
  });
}

void RegionCheck::Check() {
  GuardedLoanByRegion.clear();
  // Compute liveness.
  Liveness liveness(env, *this);
#if DEBUG_PRINT
  liveness.print();
#endif
  // Add inference constraints.
  PopulateInference(liveness);

  // Solve inference constraints, reporting any errors.
  infer.Solve(env);

  // === Direction H: bind a guarded borrow to the lock interval ===
  // After Solve, each loan's region (std::set<Point>) precisely contains all of
  // its use points with control flow already resolved. For a loan taken from a
  // GUARDED_BY(L) field, if its region contains any point that is "after the
  // release of the matching lock L (reachable in the CFG)", the borrow is used
  // after unlock -- report an error.
  if (!GuardedLoanByRegion.empty()) {
    const ASTContext &Ctx = env.Ctx;
    llvm::BumpPtrAllocator Allocator;
    threadSafety::til::MemRegionRef Arena(&Allocator);
    threadSafety::SExprBuilder Builder(Arena);
    std::map<RegionName, threadSafety::CapabilityExpr> GuardedLocks;
    for (const auto &Entry : GuardedLoanByRegion) {
      const GuardLock &GL = Entry.second;
      auto Lock = Builder.translateAttrExpr(
          GL.lockExpr, GL.access ? GL.access->getMemberDecl() : nullptr, GL.access);
      Lock = resolveLock(Lock, Builder, Arena);
      if (!Lock.shouldIgnore())
        GuardedLocks.emplace(Entry.first, Lock);
    }
    // 1) Scan the CFG: collect release sites (lock base+field, owning block and
    //    index) and a program-point -> Stmt map for diagnostic locations.
    struct ReleaseSite {
      const CFGBlock *block;
      unsigned index;
      const ValueDecl *lockDecl;
      const Expr *inst;
      bool instIsPtr;
      // Nonempty for a free-function contract instantiated at the call site.
      threadSafety::CapabilityExpr capability;
    };
    llvm::SmallVector<ReleaseSite, 8> releases;
    std::map<Point, const Stmt *> pointToStmt;
    for (const CFGBlock *Block : env.cfg.const_reverse_nodes()) {
      for (CFGBlock::const_iterator it = Block->begin(), ei = Block->end();
           it != ei; ++it) {
        unsigned index = std::distance(Block->begin(), it) + 1;
        Point point(Block->getBlockID(), index);
        const CFGElement &elem = *it;
        if (!elem.getAs<CFGStmt>())
          continue;
        const Stmt *S = elem.castAs<CFGStmt>().getStmt();
        pointToStmt[point] = S;
        const Stmt *T = S;
        if (const auto *E = dyn_cast<Expr>(T))
          T = E->IgnoreImplicit();
        if (const auto *CE = dyn_cast<CallExpr>(T)) {
          llvm::SmallVector<GuardLock, 2> ReleasedLocks;
          getReleaseLocks(CE, ReleasedLocks);
          for (const GuardLock &Lock : ReleasedLocks)
            releases.push_back(
                {Block, index, Lock.lockDecl, Lock.inst, Lock.instIsPtr, {}});
          // The thread-safety builder substitutes actual arguments by parameter
          // index, including parameters referenced through a redeclaration.
          if (!isa<MemberExpr>(CE->getCallee()->IgnoreParenImpCasts())) {
            if (const FunctionDecl *FD = getCalleeDeclLoose(CE)) {
              for (const auto *Release :
                   FD->specific_attrs<ReleaseCapabilityAttr>()) {
                for (const Expr *Arg : Release->args()) {
                  auto Lock = Builder.translateAttrExpr(Arg, FD, CE);
                  Lock = resolveLock(Lock, Builder, Arena);
                  if (!Lock.shouldIgnore())
                    releases.push_back(
                        {Block, index, nullptr, nullptr, false, Lock});
                }
              }
            }
          }
        }
      }
    }
    if (!releases.empty()) {
      // 2) A guarded loan crosses its lock's release iff the loan is still in
      //    scope at a CFG successor of the release point. Using the successor
      //    (not block reachability) keeps loops correct: a back-edge successor
      //    is the loop latch, which is not in the loan's region unless the loan
      //    genuinely lives across the release.
      std::set<RegionName> reported;
      for (const CFGBlock *Block : env.cfg.const_reverse_nodes()) {
        for (CFGBlock::const_iterator it = Block->begin(), ei = Block->end();
             it != ei; ++it) {
          Point point(Block->getBlockID(),
                      std::distance(Block->begin(), it) + 1);
          auto AMIt = actionMap.find(point);
          if (AMIt == actionMap.end())
            continue;
          for (const std::unique_ptr<Action> &action : AMIt->second) {
            const auto *AB = dyn_cast<ActionBorrow>(action.get());
            if (!AB)
              continue;
            auto GIt = GuardedLoanByRegion.find(AB->RNR);
            if (GIt == GuardedLoanByRegion.end())
              continue;
            if (reported.count(AB->RNR))
              continue;
            const GuardLock &GL = GIt->second;
            const Region &region = getRegion(AB->RNR);
            bool done = false;
            for (unsigned r = 0; r < releases.size() && !done; ++r) {
              const ReleaseSite &RS = releases[r];
              if (!RS.capability.shouldIgnore()) {
                auto LockIt = GuardedLocks.find(AB->RNR);
                if (LockIt == GuardedLocks.end() ||
                    !RS.capability.equals(LockIt->second))
                  continue;
              } else {
                if (RS.lockDecl != GL.lockDecl)
                  continue;
                // A field lock must belong to the same instance.
                if (isa<FieldDecl>(GL.lockDecl) &&
                    (RS.instIsPtr != GL.instIsPtr ||
                     !exprEquiv(RS.inst, GL.inst, Ctx)))
                  continue;
              }
              Point relPoint(RS.block->getBlockID(), RS.index);
              bool crosses = false;
              for (Point sp : env.SuccessorPoints(relPoint))
                if (region.MayContain(sp)) {
                  crosses = true;
                  break;
                }
              if (!crosses)
                continue;
              // The loan is still in scope after this release. Report at the
              // release point: unlike uses rewritten into A-normal form, the
              // release call keeps a stable original source location.
              SourceLocation lockLoc;
              auto RIt = pointToStmt.find(relPoint);
              if (RIt != pointToStmt.end() && RIt->second)
                lockLoc = RIt->second->getBeginLoc();
              reporter.ForGuardedAfterRelease(lockLoc, SourceLocation());
              reported.insert(AB->RNR);
              done = true;
            }
          }
        }
      }
    }
  }

  // Compute loans in scope at each point.
  LoansInScope LIS(env, *this);

#if DEBUG_PRINT
  llvm::outs() << "========== BorrowCk ==========\n";
#endif
  // Run the borrow check, reporting any errors.
  BorrowCk(env, *this, LIS);
}

RegionName RegionCheck::getRegionName(Decl *D) {
  if (declToRegionNameMap.find(D) != declToRegionNameMap.end())
    return declToRegionNameMap[D];
  RegionName RN = RegionName::Create();
#if DEBUG_PRINT
  llvm::outs() << "Decl: { " << cast<VarDecl>(D)->getName() << " } => "
               << RN.print() << '\n';
#endif
  declToRegionNameMap[D] = RN;
  // Ensure that the region variable corresponding to RN exists.
  (void)getRegionVariable(RN);
  return RN;
}

RegionName RegionCheck::getRegionName(Stmt *S) {
  if (stmtToRegionNameMap.find(S) != stmtToRegionNameMap.end())
    return stmtToRegionNameMap[S];
  RegionName RN = RegionName::Create();
#if DEBUG_PRINT
  llvm::outs() << "Stmt: { " << S->getStmtClassName() << " } => " << RN.print()
               << '\n';
#endif
  stmtToRegionNameMap[S] = RN;
  // Ensure that the region variable corresponding to RN exists.
  (void)getRegionVariable(RN);
  return RN;
}

/// Given a RegionName, returns the corresponding RegionVariable from regionMap.
/// If not existing, insert it into regionMap and return it.
RegionVariable RegionCheck::getRegionVariable(RegionName Name) {
  if (regionMap.find(Name) != regionMap.end())
    return regionMap[Name];
  RegionVariable RV = infer.AddVar(Name);
  regionMap[Name] = RV;
  return RV;
}

/// Given a RegionName, returns the corresponding Region from InferenceContext.
const Region &RegionCheck::getRegion(RegionName RN) const {
  assert(regionMap.find(RN) != regionMap.end() &&
         ("no region variable ever created with name: " + RN.print()).c_str());
  RegionVariable RV = regionMap.at(RN);
  return infer.getRegion(RV);
}

/// EnsureBorrowSource - Add any relations between regions that are needed to
/// ensures that reborrows live long enough.
/// Specifically, if we borrow something like `*r` for `'a`,
/// where `r: &'b i32`, then `'b: 'a` is required.
void RegionCheck::EnsureBorrowSource(Point SuccPoint,
                                     RegionName BorrowRegionName,
                                     const std::unique_ptr<Path> &SourcePath) {
#if DEBUG_PRINT
  llvm::outs() << "EnsureBorrowSource(" << SuccPoint.print() << ", "
               << BorrowRegionName.print() << ", " << SourcePath->print()
               << ")\n";
#endif
  for (const Path *prefix : SourcePath->supportingPrefixes()) {
    switch (prefix->type) {
    case Path::PathType::Var: {
      return;
    }
    case Path::PathType::Extension: {
      if (prefix->base->ty.isBorrowQualified() && prefix->base->D != nullptr) {
        RegionName RefRegionName = getRegionName(prefix->base->D);
        RegionVariable BorrowRV = getRegionVariable(BorrowRegionName);
        RegionVariable RefRV = getRegionVariable(RefRegionName);
        infer.AddOutLives(BorrowRV, RefRV, SuccPoint);
      }
      break;
    }
    default:
      break;
    }
  }
}

void RegionCheck::RelateRegions(Point SuccPoint, RegionName Sub,
                                RegionName Sup) {
  RegionVariable SubRV = getRegionVariable(Sub);
  RegionVariable SupRV = getRegionVariable(Sup);
#if DEBUG_PRINT
  llvm::outs() << "RelateRegions: " << SubRV.print() << " : " << SupRV.print()
               << " @ " << SuccPoint.print() << '\n';
#endif
  infer.AddOutLives(SupRV, SubRV, SuccPoint);
}

/// If the return type of a function is borrow qualifed or has borrow fields,
/// we relate a free region to function parameters.
void RegionCheck::PreprocessForParamAndReturn() {
  if (!IsTrackedType(env.fd.getReturnType()))
    return;

  RegionName ParamRN = RegionName::Create();
  for (ParmVarDecl *PVD : env.fd.parameters()) {
    if (IsTrackedType(PVD->getType())) {
#if DEBUG_PRINT
      llvm::outs() << "Decl: { " << cast<VarDecl>(PVD)->getName() << " } => "
                   << ParamRN.print() << '\n';
#endif
      declToRegionNameMap[PVD] = ParamRN;
    }
  }

  RegionName FreeRN = RegionName::CreateFree();
  // This is sort of a hack, but for the free region `'region_r`, we will wind
  // up with a region variable. We want that region variable to be inferred to
  // precisely the set: `{G, End('region_r)}`, where `G` is all the points in
  // the control-flow graph, and `End('region_r)` is the end-point of
  // `'region_r`. We are enforcing (in inference) that `'region_r` doesn't get
  // inferred to some larger region.
  RegionVariable FreeRV = getRegionVariable(FreeRN);
  for (const CFGBlock *block : env.cfg.const_nodes()) {
    unsigned blockID = block->getBlockID();
    for (CFGBlock::const_iterator it = block->begin(), ei = block->end();
         it != ei; ++it) {
      Point point(blockID, std::distance(block->begin(), it) + 1);
      infer.AddLivePoint(FreeRV, point);
    }
  }
  infer.AddLivePoint(FreeRV, Point(Point::EndBlockID, Point::EndIndex));
  infer.CapVar(FreeRV);
}

/// Traverse each statement in the CFG, check the corresponding actions and
/// report erros according to the loans in scope information.
void clang::borrow::BorrowCk(const Environment &env, RegionCheck &rc,
                             LoansInScope &LIS) {
  LIS.Walk([&](Point point, const Stmt *S,
               const llvm::SmallVector<Loan> &loans) -> void {
    BorrowCheck borrowck(rc.getReporter(), env, point, loans);
#if DEBUG_PRINT
    llvm::outs() << "Point: " << point.print() << '\n';
    llvm::outs() << "Loans: [\n";
    for (const Loan &loan : loans) {
      llvm::outs() << loan.print() << ",\n";
    }
    llvm::outs() << "]\n";
#endif
    if (rc.getActionMap().find(point) != rc.getActionMap().end()) {
      const auto &actions = rc.getActionMap().at(point);
      for (const std::unique_ptr<Action> &action : actions) {
        borrowck.CheckAction(action);
      }
    }
  });
}

// Entry point of borrow checker.
void clang::borrow::runBorrowChecker(const FunctionDecl &fd, const CFG &cfg,
                                     ASTContext &Ctx,
                                     BorrowDiagReporter &Reporter) {
  RegionCheck RC(fd, cfg, Ctx, Reporter);
  RC.Check();
}

#endif
