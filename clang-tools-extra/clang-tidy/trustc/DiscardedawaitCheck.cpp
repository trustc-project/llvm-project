//===--- DiscardedawaitCheck.cpp - clang-tidy -----------------------------===//

#include "DiscardedawaitCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void DiscardedawaitCheck::registerMatchers(MatchFinder *Finder) {
  // Match _Await expressions whose result is discarded (standalone statement).
  Finder->addMatcher(
      awaitExpr(hasParent(
          exprWithCleanups(hasParent(compoundStmt()))
      )).bind("discarded_await"),
      this);

  // Also match _Await directly inside compound statements.
  Finder->addMatcher(
      awaitExpr(hasParent(compoundStmt())).bind("discarded_await"),
      this);
}

void DiscardedawaitCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *AE = Result.Nodes.getNodeAs<AwaitExpr>("discarded_await");
  if (!AE)
    return;

  SourceLocation Loc = AE->getBeginLoc();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "result of '_Await' expression is discarded");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
