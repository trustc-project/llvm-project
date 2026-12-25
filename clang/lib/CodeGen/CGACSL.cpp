//===-- CGACSL.cpp - Code generation for ACSL contract annotations --------===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//
//
// Emits the verification intrinsics for ACSL contracts:
//   * `requires` clauses are assumed at the callee entry and checked at every
//     direct call site;
//   * `ensures` clauses are checked once in the return block;
//   * `\old(expr)` is snapshotted at function entry;
//   * `\result` reads the return value.
//
// All checks carry the source location of the clause.
//
//===----------------------------------------------------------------------===//

#include "CodeGenFunction.h"
#include "clang/Basic/AcslContractKind.h"
#include "clang/AST/AcslContractExpr.h"
#include "clang/AST/Attr.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"

using namespace clang;
using namespace CodeGen;

namespace {

constexpr unsigned AcslRequiresKind =
    static_cast<unsigned>(AcslContractKind::Requires);
constexpr unsigned AcslEnsuresKind =
    static_cast<unsigned>(AcslContractKind::Ensures);

/// Returns whether \p S contains a `\result` reference.
bool containsAcslResult(const Stmt* S) {
  if (!S)
    return false;
  if (const auto* E = dyn_cast<CallExpr>(S)) {
    const FunctionDecl* FD = E->getDirectCallee();
    if (FD && FD->getBuiltinID() == Builtin::BI__builtin_acsl_result)
      return true;
  }
  for (const Stmt* Child : S->children())
    if (containsAcslResult(Child))
      return true;
  return false;
}

/// Collects, without duplicates, the parameters a contract expression refers to.
void collectAcslParams(const Stmt *S, SmallVectorImpl<const ParmVarDecl *> &Out) {
  if (!S)
    return;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
    if (const auto *P = dyn_cast<ParmVarDecl>(Ref->getDecl()))
      if (!llvm::is_contained(Out, P))
        Out.push_back(P);
  for (const Stmt *Child : S->children())
    collectAcslParams(Child, Out);
}

/// Marks every instruction emitted inside the scope as compiler-generated
/// contract code, so analyzers do not report it (for example as dead code).
class SyntheticACSLRegion {
  CodeGenFunction &CGF;
  llvm::Function *Fn;
  llvm::BasicBlock *Start;
  llvm::Instruction *StartLast;
  llvm::SmallPtrSet<const llvm::BasicBlock *, 16> Existing;

public:
  explicit SyntheticACSLRegion(CodeGenFunction &CGF)
      : CGF(CGF), Fn(CGF.CurFn), Start(CGF.Builder.GetInsertBlock()) {
    if (!Fn)
      return;
    for (const llvm::BasicBlock &BB : *Fn)
      Existing.insert(&BB);
    // Everything appended to the starting block after this instruction belongs
    // to the region. Allocas are inserted at the top of the block, so they stay
    // outside even when the insertion point is at the end.
    StartLast = (Start && !Start->empty()) ? &Start->back() : nullptr;
  }

  ~SyntheticACSLRegion() {
    if (!Fn)
      return;
    llvm::MDNode *Tag = llvm::MDNode::get(Fn->getContext(), {});
    for (llvm::BasicBlock &BB : *Fn) {
      const bool IsStart = &BB == Start;
      // Existing blocks are marked from the starting instruction onwards. A
      // new (or initially empty start) block is marked entirely.
      bool After = !Existing.count(&BB) || (IsStart && StartLast == nullptr);
      for (llvm::Instruction &I : BB) {
        if (!After) {
          if (!IsStart || &I != StartLast)
            continue;
          After = true;
          continue;
        }
        I.setMetadata("tc.acsl.synthetic", Tag);
      }
    }
  }
};

/// Returns the source text of a contract expression, for the report.
std::string acslPredicateText(ASTContext &C, const Expr *Predicate,
                              StringRef Override) {
  // Prefer the source text recorded on the attribute: the expression range
  // cannot spell a trailing `\result` or `\null`.
  if (!Override.empty())
    return Override.str();
  if (!Predicate)
    return std::string();
  std::string Text =
      Lexer::getSourceText(
          CharSourceRange::getTokenRange(Predicate->getSourceRange()),
          C.getSourceManager(), C.getLangOpts())
          .str();
  // A trailing backslash is the synthetic \null literal.
  if (StringRef(Text).endswith("\\"))
    Text += "null";
  return Text;
}

} // end anonymous namespace

llvm::Value *CodeGenFunction::EmitACSLBool(const Expr *Cond) {
  return EvaluateExprAsBool(Cond);
}

void CodeGenFunction::EmitACSLIntrinsic(StringRef Name, llvm::Value *Cond,
                                        SourceLocation Loc, StringRef Kind,
                                        const Expr *Predicate,
                                        SourceLocation CallSite,
                                        SourceLocation Origin,
                                        StringRef PredicateText) {
  llvm::LLVMContext &Ctx = getLLVMContext();
  llvm::FunctionType *FT = llvm::FunctionType::get(
      llvm::Type::getVoidTy(Ctx), {llvm::Type::getInt32Ty(Ctx)},
      /*isVarArg=*/false);
  llvm::FunctionCallee Callee = CGM.getModule().getOrInsertFunction(Name, FT);
  llvm::Value *Arg =
      Builder.CreateIntCast(Cond, llvm::Type::getInt32Ty(Ctx),
                            /*isSigned=*/false, "acsl.cond");

  // The check must be attributed to the clause, not to the surrounding code.
  llvm::CallInst *Call = nullptr;
  {
    ApplyDebugLocation DL(*this, Loc);
    Call = Builder.CreateCall(Callee, {Arg});
  }

  // Record the clause in the IR for the report.
  const SourceManager &SM = getContext().getSourceManager();
  auto *Origins = CGM.getModule().getOrInsertNamedMetadata("tc.acsl.origins");
  auto Int = [&](unsigned N) -> llvm::Metadata * {
    return llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(Int32Ty, N));
  };
  auto AddLocation = [&](SmallVectorImpl<llvm::Metadata *> &Fields,
                         SourceLocation L) {
    PresumedLoc P = SM.getPresumedLoc(L);
    if (P.isInvalid())
      return;
    SmallString<256> Path(P.getFilename());
    SM.getFileManager().makeAbsolutePath(Path);
    Fields.push_back(llvm::MDString::get(Ctx, Path));
    Fields.push_back(Int(P.getLine()));
    Fields.push_back(Int(P.getColumn()));
  };
  SmallVector<llvm::Metadata *, 9> Fields{
      Int(Origins->getNumOperands()), llvm::MDString::get(Ctx, Kind),
      llvm::MDString::get(
          Ctx, acslPredicateText(getContext(), Predicate, PredicateText))};
  // The clause location is the origin; a precondition checked at a call site
  // has the call location as its diagnostic location instead.
  AddLocation(Fields, Origin.isValid() ? Origin : Loc);
  if (CallSite.isValid())
    AddLocation(Fields, CallSite);
  auto *MD = llvm::MDNode::get(Ctx, Fields);
  Origins->addOperand(MD);
  Call->setMetadata("tc.acsl", MD);
}

void CodeGenFunction::EmitACSLNotChecked(const FunctionDecl *Callee,
                                         SourceLocation Loc, StringRef Reason) {
  getContext().getDiagnostics().Report(
      Loc, diag::warn_acsl_contract_not_checked)
      << Callee->getName() << Reason;
}

void CodeGenFunction::EmitACSLAssume(llvm::Value *Cond, SourceLocation Loc) {
  // Emitted as `if (!cond) __builtin_unreachable();`, which the analyzer uses
  // to refine the state.
  llvm::BasicBlock *Cont = createBasicBlock("acsl.assume.end");
  llvm::BasicBlock *Fail = createBasicBlock("acsl.assume.fail");
  {
    ApplyDebugLocation DL(*this, Loc);
    Builder.CreateCondBr(Cond, Cont, Fail);
  }
  EmitBlock(Fail);
  {
    ApplyDebugLocation DL(*this, Loc);
    EmitUnreachable(Loc);
  }
  EmitBlock(Cont);
}

llvm::Value *CodeGenFunction::EmitACSLGuardedOld(
    const Expr *Arg, ArrayRef<AcslOldGuard> Guards) {
  if (Guards.empty())
    return EmitScalarExpr(Arg);

  // Evaluate the guard, then reach the memory read only when it holds. On the
  // short-circuited paths the value is zero.
  const AcslOldGuard &Guard = Guards.front();
  llvm::Value *Cond = EvaluateExprAsBool(Guard.Cond);
  if (!Guard.Positive)
    Cond = Builder.CreateNot(Cond, "acsl.old.guard");

  llvm::BasicBlock *Eval = createBasicBlock("acsl.old.eval");
  llvm::BasicBlock *Skip = createBasicBlock("acsl.old.skip");
  llvm::BasicBlock *End = createBasicBlock("acsl.old.end");
  Builder.CreateCondBr(Cond, Eval, Skip);

  EmitBlock(Eval);
  llvm::Value *Value = EmitACSLGuardedOld(Arg, Guards.drop_front());
  llvm::BasicBlock *EvalEnd = Builder.GetInsertBlock();
  Builder.CreateBr(End);

  EmitBlock(Skip);
  Builder.CreateBr(End);

  EmitBlock(End);
  auto *Phi = Builder.CreatePHI(Value->getType(), 2, "acsl.old.value");
  Phi->addIncoming(Value, EvalEnd);
  Phi->addIncoming(llvm::Constant::getNullValue(Value->getType()), Skip);

  // These blocks are compiler-generated; dropping their source locations keeps
  // the dead code checker quiet on paths the postcondition never takes.
  for (llvm::BasicBlock *BB : {Eval, Skip, End})
    for (llvm::Instruction &I : *BB)
      I.setDebugLoc(llvm::DebugLoc());

  return Phi;
}

void CodeGenFunction::EmitACSLContractsAtEntry() {
  const auto *FD = dyn_cast_or_null<FunctionDecl>(CurCodeDecl);
  if (!FD)
    return;
  AcslContractFD = FD;
  SyntheticACSLRegion Region(*this);

  // A contract written on a prototype refers to the ParmVarDecls of that
  // declaration, whereas only the definition's parameters have storage here.
  // Alias every redeclaration's parameter (by position) to the definition's.
  for (const FunctionDecl *Redecl : FD->redecls()) {
    if (Redecl == FD || Redecl->getNumParams() != FD->getNumParams())
      continue;
    for (unsigned I = 0, N = FD->getNumParams(); I != N; ++I) {
      auto It = LocalDeclMap.find(FD->getParamDecl(I));
      if (It != LocalDeclMap.end())
        LocalDeclMap.insert(
            std::make_pair(Redecl->getParamDecl(I), It->second));
    }
  }

  // Preconditions come first: the postconditions refer to the state narrowed
  // by them.
  for (const auto *A : FD->specific_attrs<AcslContractAttr>()) {
    if (A->getKind() != AcslRequiresKind)
      continue;
    const SourceLocation Loc = A->getLoc();
    // The entry point has no caller that could be blamed, so its precondition
    // is reported here; elsewhere the caller reports it.
    if (FD->isMain())
      EmitACSLIntrinsic("__ikos_requires_assert", EmitACSLBool(A->getCond()),
                        Loc, "requires", A->getCond(), {}, {},
                        A->getPredicate());
    // Re-evaluate the condition for the assumption, so that the analyzer can
    // refine the state from the branch it guards.
    EmitACSLAssume(EmitACSLBool(A->getCond()), Loc);
  }

  // A parameter mentioned by a postcondition denotes its entry value: save it
  // before the body can modify it.
  SmallVector<const ParmVarDecl *, 4> Params;
  for (const auto *A : FD->specific_attrs<AcslContractAttr>())
    if (A->getKind() == AcslEnsuresKind)
      collectAcslParams(A->getCond(), Params);
  for (const ParmVarDecl *P : Params) {
    auto It = LocalDeclMap.find(P);
    if (It == LocalDeclMap.end() || !P->getType()->isScalarType())
      continue;
    llvm::Value *Value = EmitLoadOfScalar(It->second, /*Volatile=*/false,
                                          P->getType(), P->getLocation());
    Address Addr = CreateMemTemp(P->getType(), "acsl.param");
    Builder.CreateStore(Value, Addr);
    AcslEntryParams.push_back({P, Addr});
  }

  SmallVector<AcslOldAccess, 4> OldAccesses;
  for (const auto *A : FD->specific_attrs<AcslContractAttr>())
    if (A->getKind() == AcslEnsuresKind)
      collectAcslOldAccesses(A->getCond(), {}, OldAccesses);

  // Snapshot `\old(expr)` before any statement of the function runs.
  for (const AcslOldAccess &Access : OldAccesses) {
    const Expr *Arg = Access.Call->getArg(0);
    llvm::Value *Value = EmitACSLGuardedOld(Arg, Access.Guards);
    Address Addr = CreateMemTemp(Arg->getType(), "acsl.old");
    {
      // The slot and the store are synthetic; keep them out of the source map.
      ApplyDebugLocation NoLoc = ApplyDebugLocation::CreateEmpty(*this);
      Builder.CreateStore(Value, Addr);
    }
    AcslOldValues.push_back({Access.Call, Addr});
  }
}

void CodeGenFunction::EmitACSLEnsures() {
  const FunctionDecl *FD = AcslContractFD;
  if (!FD || !HaveInsertPoint())
    return;
  SyntheticACSLRegion Region(*this);

  // Evaluate the postconditions with the parameters bound to their entry
  // values, then restore the bindings of the (possibly modified) parameters.
  SmallVector<std::pair<const ParmVarDecl *, Address>, 4> Saved;
  for (auto &Entry : AcslEntryParams) {
    auto It = LocalDeclMap.find(Entry.first);
    Saved.push_back({Entry.first, It == LocalDeclMap.end() ? Address::invalid()
                                                           : It->second});
    LocalDeclMap.erase(Entry.first);
    LocalDeclMap.insert(std::make_pair(Entry.first, Entry.second));
  }

  for (const auto *A : FD->specific_attrs<AcslContractAttr>()) {
    if (A->getKind() != AcslEnsuresKind)
      continue;
    const SourceLocation Loc = A->getLoc();
    llvm::Value *Cond = EmitACSLBool(A->getCond());
    EmitACSLIntrinsic("__ikos_ensures_assert", Cond, Loc, "ensures",
                      A->getCond(), {}, {}, A->getPredicate());
    // Assume the postcondition as well, so the code after the exit is only
    // reachable where it holds. Re-evaluating lets the analyzer refine the
    // state from the guarded branch.
    EmitACSLAssume(EmitACSLBool(A->getCond()), Loc);
  }

  for (auto &Entry : Saved) {
    LocalDeclMap.erase(Entry.first);
    if (Entry.second.isValid())
      LocalDeclMap.insert(std::make_pair(Entry.first, Entry.second));
  }
}

RValue CodeGenFunction::EmitACSLContractCall(const CallExpr* E,
                                             const FunctionDecl* Callee,
                                             ReturnValueSlot ReturnValue) {
  SmallVector<const AcslContractAttr*, 4> Requires, Ensures;
  for (const auto* A : Callee->specific_attrs<AcslContractAttr>()) {
    if (A->getKind() == AcslRequiresKind)
      Requires.push_back(A);
    else if (A->getKind() == AcslEnsuresKind)
      Ensures.push_back(A);
  }
  if (Requires.empty() && Ensures.empty())
    return EmitCallExprInner(E, ReturnValue);

  // Contract evaluation binds parameters to temporary copies of the arguments,
  // so the call must be prototyped and scalar. A side-effecting argument is
  // evaluated once into a temporary.
  const SourceLocation CallLoc = E->getExprLoc();
  if (Callee->isVariadic() || E->getNumArgs() != Callee->getNumParams()) {
    EmitACSLNotChecked(Callee, CallLoc,
                       "the call is variadic or its argument count differs "
                       "from the declaration");
    return EmitCallExprInner(E, ReturnValue);
  }
  for (const Expr* Arg : E->arguments())
    if (Arg->HasSideEffects(getContext()) &&
        !Arg->getType()->isScalarType()) {
      EmitACSLNotChecked(Callee, CallLoc,
                         "an argument with side effects is not scalar");
      return EmitCallExprInner(E, ReturnValue);
    }
  for (const ParmVarDecl* P : Callee->parameters())
    if (!P->getType()->isScalarType()) {
      EmitACSLNotChecked(Callee, CallLoc, "not every parameter is scalar");
      return EmitCallExprInner(E, ReturnValue);
    }

  const QualType RetTy = Callee->getReturnType();
  const bool ScalarResult = RetTy->isScalarType();

  // `\old` snapshots of aggregates and `\result` without a scalar result
  // cannot be modelled at a call site.
  bool AssumeEnsures = true;
  for (const auto* A : Ensures) {
    if (!ScalarResult && containsAcslResult(A->getCond())) {
      AssumeEnsures = false;
      continue;
    }
    SmallVector<AcslOldAccess, 4> Olds;
    collectAcslOldAccesses(A->getCond(), {}, Olds);
    for (const AcslOldAccess& Old : Olds)
      if (!Old.Call->getArg(0)->getType()->isScalarType())
        AssumeEnsures = false;
  }
  if (!AssumeEnsures)
    EmitACSLNotChecked(Callee, CallLoc,
                       "the postcondition cannot be evaluated at the call "
                       "site (aggregate \\result or \\old)");

  // --- before the call ------------------------------------------------------

  // Evaluate every argument before binding anything, because a direct
  // self-recursive call shares the callee and caller parameters.
  SmallVector<llvm::Value*, 4> ArgValues;
  ArgValues.reserve(E->getNumArgs());
  for (const Expr* Arg : E->arguments())
    ArgValues.push_back(EmitScalarExpr(Arg));

  // A side-effecting argument is evaluated only once; the call reads the value
  // back through an opaque value mapping.
  SmallVector<Expr*, 4> CallArgs;
  for (const Expr* Arg : E->arguments())
    CallArgs.push_back(const_cast<Expr*>(Arg));
  SmallVector<std::unique_ptr<OpaqueValueMapping>, 4> Mappings;
  for (unsigned I = 0, N = CallArgs.size(); I != N; ++I) {
    if (!CallArgs[I]->HasSideEffects(getContext()))
      continue;
    auto* OVE = new (getContext()) OpaqueValueExpr(
        E->getExprLoc(), CallArgs[I]->getType(), VK_PRValue);
    CallArgs[I] = OVE;
    Mappings.push_back(std::make_unique<OpaqueValueMapping>(
        *this, OVE, RValue::get(ArgValues[I])));
  }

  // `\old(expr)` in a postcondition denotes the value before the call.
  const size_t OldBase = AcslOldValues.size();
  SmallVector<std::pair<const ParmVarDecl*, Address>, 4> Saved;

  // Everything from here to the call itself is compiler-generated.
  {
    SyntheticACSLRegion Region(*this);
    // Bind the callee parameters to the argument values while the contract is
    // evaluated, saving any existing binding (a recursive call shares the
    // parameter declarations). Bind the parameters of every redeclaration by
    // position.
    SmallVector<Address, 4> ArgSlots;
    for (unsigned I = 0, N = Callee->getNumParams(); I != N; ++I) {
      const ParmVarDecl* P = Callee->getParamDecl(I);
      Address Addr = CreateMemTemp(P->getType(), "acsl.arg");
      Builder.CreateStore(ArgValues[I], Addr);
      ArgSlots.push_back(Addr);
    }
    for (const FunctionDecl* Redecl : Callee->redecls()) {
      if (Redecl->getNumParams() != Callee->getNumParams())
        continue;
      for (unsigned I = 0, N = Redecl->getNumParams(); I != N; ++I) {
        const ParmVarDecl* P = Redecl->getParamDecl(I);
        auto It = LocalDeclMap.find(P);
        Saved.push_back({P, It == LocalDeclMap.end() ? Address::invalid()
                                                     : It->second});
        LocalDeclMap.erase(P);
        LocalDeclMap.insert(std::make_pair(P, ArgSlots[I]));
      }
    }

    for (const auto* A : Requires) {
      llvm::Value* Cond = EmitACSLBool(A->getCond());
      EmitACSLIntrinsic("__ikos_requires_assert", Cond, CallLoc, "requires",
                        A->getCond(), CallLoc, A->getLoc(),
                        A->getPredicate());
    }

    if (AssumeEnsures) {
      SmallVector<AcslOldAccess, 4> Olds;
      for (const auto* A : Ensures)
        collectAcslOldAccesses(A->getCond(), {}, Olds);
      for (const AcslOldAccess& Old : Olds) {
        const Expr* Arg = Old.Call->getArg(0);
        llvm::Value* Value = EmitACSLGuardedOld(Arg, Old.Guards);
        Address Addr = CreateMemTemp(Arg->getType(), "acsl.old");
        Builder.CreateStore(Value, Addr);
        AcslOldValues.push_back({Old.Call, Addr});
      }
    }
  }

  // --- the call itself ------------------------------------------------------

  RValue Result = Mappings.empty()
                      ? EmitCallExprInner(E, ReturnValue)
                      : EmitCallExprInner(
                            CallExpr::Create(getContext(),
                                             const_cast<Expr*>(E->getCallee()),
                                             CallArgs, E->getType(),
                                             E->getValueKind(), E->getExprLoc(),
                                             E->getFPFeatures()),
                            ReturnValue);

  // --- after the call -------------------------------------------------------

  if (AssumeEnsures) {
    SyntheticACSLRegion Region(*this);
    const Address SavedCallResult = AcslCallResult;
    if (ScalarResult && Result.isScalar()) {
      Address Addr = CreateMemTemp(RetTy, "acsl.result");
      Builder.CreateStore(Result.getScalarVal(), Addr);
      AcslCallResult = Addr;
    }
    // The postcondition is assumed in the caller even if it could not be
    // proven in the callee.
    for (const auto* A : Ensures)
      EmitACSLAssume(EmitACSLBool(A->getCond()), CallLoc);
    AcslCallResult = SavedCallResult;
    while (AcslOldValues.size() > OldBase)
      AcslOldValues.pop_back();
  }

  for (auto& Entry : Saved) {
    LocalDeclMap.erase(Entry.first);
    if (Entry.second.isValid())
      LocalDeclMap.insert(std::make_pair(Entry.first, Entry.second));
  }

  return Result;
}
