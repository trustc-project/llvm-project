//===-- ParseACSL.cpp - Lowering of ACSL contract annotations -------------===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//
//
// Statement annotations (`assert`, `admit`) are rewritten into calls to the
// matching verification builtins and parsed as ordinary statements. Function
// contracts (`requires`, `ensures`) are parsed with the callee's parameters in
// scope and stored as AcslContract attributes on the function, so that code
// generation can place the checks at call sites and at the function exits.
//
//===----------------------------------------------------------------------===//

#include "clang/AST/ASTContext.h"
#include "clang/AST/AcslContractExpr.h"
#include "clang/AST/Attr.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/DiagnosticParse.h"
#include "clang/Parse/Parser.h"
#include "clang/Sema/Scope.h"

using namespace clang;

namespace {

/// Returns whether \p S contains a reference to the builtin \p BuiltinID.
bool containsAcslBuiltin(const Stmt *S, unsigned BuiltinID) {
  if (!S)
    return false;
  if (const auto *E = dyn_cast<CallExpr>(S)) {
    const FunctionDecl *FD = E->getDirectCallee();
    if (FD && FD->getBuiltinID() == BuiltinID)
      return true;
  }
  for (const Stmt *Child : S->children())
    if (containsAcslBuiltin(Child, BuiltinID))
      return true;
  return false;
}

/// Returns whether \p S contains a `\result` reference.
bool containsAcslResult(const Stmt *S) {
  return containsAcslBuiltin(S, Builtin::BI__builtin_acsl_result);
}

/// Appends an eof sentinel and the parser's current lookahead token to \p Toks
/// so that the injected stream can be popped cleanly. Returns the number of
/// tokens to inject.
unsigned finishInjectedStream(SmallVectorImpl<Token> &Toks, SourceLocation Loc,
                              const Token &Lookahead) {
  Token Eof;
  Eof.startToken();
  Eof.setKind(tok::eof);
  Eof.setLocation(Loc);
  Toks.push_back(Eof);
  Toks.push_back(Lookahead);
  return Toks.size();
}

} // end anonymous namespace

void Parser::ParsePendingACSLStatements(SourceLocation Loc, StmtVector &Stmts,
                                        ParsedStmtContext StmtCtx) {
  SmallVector<AcslClause, 4> Clauses;
  AcslComments->takeBefore(Loc, Clauses);

  for (const AcslClause &Clause : Clauses) {
    if (!Clause.isStatement()) {
      Diag(Clause.KeywordLoc, diag::err_acsl_clause_context)
          << "'requires'/'ensures' must precede a function declaration";
      continue;
    }
    StmtResult Res = ParseACSLStatement(Clause, StmtCtx);
    if (Res.isUsable())
      Stmts.push_back(Res.get());
  }
}

StmtResult Parser::ParseACSLStatement(const AcslClause &Clause,
                                      ParsedStmtContext StmtCtx) {
  StringRef Builtin = "__builtin_acsl_admit";
  if (Clause.Kind == AcslClauseKind::Assert)
    Builtin = "__builtin_acsl_assert";
  else if (Clause.Kind == AcslClauseKind::Check)
    Builtin = "__builtin_acsl_check";

  SmallVector<Token, 24> Toks;
  AcslCommentCollector::appendIdentifierToken(PP, Toks, Clause.KeywordLoc,
                                              Builtin);
  AcslCommentCollector::appendToken(Toks, tok::l_paren, Clause.KeywordLoc);
  if (!AcslCommentCollector::buildExprTokens(PP, Clause, Toks))
    return StmtError();
  AcslCommentCollector::appendToken(Toks, tok::r_paren, Clause.KeywordLoc);
  AcslCommentCollector::appendToken(Toks, tok::semi, Clause.KeywordLoc);

  const unsigned NumToks =
      finishInjectedStream(Toks, Clause.KeywordLoc, Tok);
  // Injecting into a cached token stream requires the reinject path; those
  // tokens are not macro-expanded, so the contract tokens are expanded first.
  PP.EnterTokenStream(llvm::ArrayRef<Token>(Toks.data(), NumToks),
                      /*DisableMacroExpansion=*/false,
                      /*IsReinject=*/PP.hasUnreadCachedTokens());
  ConsumeAnyToken(); // Move onto the first synthesized token.

  StmtResult Res = ParseStatement(/*TrailingElseLoc=*/nullptr, StmtCtx);

  while (Tok.isNot(tok::eof))
    ConsumeAnyToken();
  ConsumeAnyToken(); // Pop the injected stream.

  // A statement annotation has no pre-state and no return value, so reject
  // \result and \old.
  if (Res.isUsable()) {
    if (containsAcslBuiltin(Res.get(), Builtin::BI__builtin_acsl_result)) {
      Diag(Clause.KeywordLoc, diag::err_acsl_result_in_non_ensures);
      return StmtError();
    }
    if (containsAcslBuiltin(Res.get(), Builtin::BI__builtin_acsl_old)) {
      Diag(Clause.KeywordLoc, diag::err_acsl_old_in_non_ensures);
      return StmtError();
    }
  }
  return Res;
}

ExprResult Parser::ParseACSLContractExpr(FunctionDecl *FD,
                                         const AcslClause &Clause) {
  SmallVector<Token, 24> Toks;
  if (!AcslCommentCollector::buildExprTokens(PP, Clause, Toks))
    return ExprError();

  const unsigned NumToks = finishInjectedStream(Toks, Clause.ExprEnd, Tok);
  // Use the reinject path when lookahead tokens are cached.
  PP.EnterTokenStream(llvm::ArrayRef<Token>(Toks.data(), NumToks),
                      /*DisableMacroExpansion=*/false,
                      /*IsReinject=*/PP.hasUnreadCachedTokens());
  ConsumeAnyToken(); // Move onto the first synthesized token.

  // The contract is parsed as if it appeared at the start of the function body,
  // so that the parameters are visible.
  ParseScope FnScope(this, Scope::FnScope | Scope::DeclScope |
                               Scope::CompoundStmtScope);
  Actions.ActOnReenterFunctionContext(getCurScope(), FD);
  ExprResult Res = ParseExpression();
  if (Res.isUsable())
    Res = Actions.ActOnFinishFullExpr(Res.get(), /*DiscardedValue=*/false);
  Actions.ActOnExitFunctionContext();
  FnScope.Exit();

  while (Tok.isNot(tok::eof))
    ConsumeAnyToken();
  ConsumeAnyToken(); // Pop the injected stream.
  return Res;
}

void Parser::AttachACSLContracts(Decl *D, ArrayRef<AcslClause> Clauses) {
  FunctionDecl *FD = D ? D->getAsFunction() : nullptr;
  if (!FD) {
    for (const AcslClause &Clause : Clauses)
      Diag(Clause.KeywordLoc, diag::err_acsl_contract_not_function);
    return;
  }

  bool WarnedDefinition = false;
  for (const AcslClause &Clause : Clauses) {
    if (Clause.isStatement()) {
      Diag(Clause.KeywordLoc, diag::err_acsl_clause_context)
          << "'assert'/'admit' must appear inside a function body";
      continue;
    }

    // Clang generates code function by function, so a contract written on the
    // definition is not visible to calls that appear before it. Warn once when
    // an earlier declaration exists without a contract.
    if (!WarnedDefinition) {
      if (FD->isThisDeclarationADefinition() && FD->getPreviousDecl() &&
          FD->getPreviousDecl()
              ->specific_attrs<AcslContractAttr>()
              .empty()) {
        Diag(Clause.KeywordLoc, diag::warn_acsl_contract_on_definition);
        WarnedDefinition = true;
      }
    }

    ExprResult Cond = ParseACSLContractExpr(FD, Clause);
    if (!Cond.isUsable())
      continue;

    // \result has no meaning in a precondition: the function has not returned
    // yet. Rejecting it here also avoids reading the caller's return slot when
    // the precondition is checked at a call site. \old is undefined there too:
    // a precondition is already evaluated in the pre-state.
    if (Clause.Kind == AcslClauseKind::Requires) {
      if (containsAcslResult(Cond.get())) {
        Diag(Clause.KeywordLoc, diag::err_acsl_result_in_requires);
        continue;
      }
      if (containsAcslBuiltin(Cond.get(), Builtin::BI__builtin_acsl_old)) {
        Diag(Clause.KeywordLoc, diag::err_acsl_old_in_non_ensures);
        continue;
      }
    }

    // Contract expressions are evaluated twice (check and assumption), so they
    // must not have side effects.
    if (!Cond.get()->containsErrors() &&
        acslHasSideEffects(Cond.get())) {
      Diag(Clause.KeywordLoc, diag::err_acsl_side_effect);
      continue;
    }

    // A `\old` memory read is snapshotted at entry, so its guards must have the
    // same value on entry and exit.
    if (Clause.Kind == AcslClauseKind::Ensures) {
      SmallVector<AcslOldAccess, 4> Accesses;
      collectAcslOldAccesses(Cond.get(), {}, Accesses);
      // The result does not exist in the pre-state, so \old(\result) has no
      // value to capture.
      const Expr *ResultInOld = nullptr;
      for (const AcslOldAccess &Access : Accesses)
        if (containsAcslResult(Access.Call->getArg(0))) {
          ResultInOld = Access.Call;
          break;
        }
      if (ResultInOld) {
        Diag(ResultInOld->getExprLoc(), diag::err_acsl_result_in_old);
        continue;
      }
      const Expr *Bad = nullptr;
      for (const AcslOldAccess &Access : Accesses) {
        if (!acslReadsMemory(Access.Call->getArg(0)))
          continue;
        for (const AcslOldGuard &Guard : Access.Guards)
          if (!acslEntryStable(Guard.Cond)) {
            Bad = Access.Call;
            break;
          }
        if (Bad)
          break;
      }
      if (Bad) {
        Diag(Bad->getExprLoc(), diag::err_acsl_old_guard_not_stable);
        continue;
      }
    }

    const auto Kind = Clause.Kind == AcslClauseKind::Requires
                          ? AcslContractKind::Requires
                          : AcslContractKind::Ensures;
    FD->addAttr(AcslContractAttr::CreateImplicit(
        Actions.getASTContext(), static_cast<unsigned>(Kind), Cond.get(),
        Clause.Predicate, SourceRange(Clause.KeywordLoc)));
  }
}
