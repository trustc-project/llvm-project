//===--- UnsafeblocksizeCheck.cpp - clang-tidy ----------------------------===//

#include "UnsafeblocksizeCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void UnsafeblocksizeCheck::registerMatchers(MatchFinder *Finder) {
  // Match compound statements inside _Safe functions, then filter in the
  // callback for those that are _Unsafe blocks.
  Finder->addMatcher(
      compoundStmt(hasAncestor(functionDecl(hasSafeZone())))
          .bind("block"),
      this);
}

void UnsafeblocksizeCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *CS = Result.Nodes.getNodeAs<CompoundStmt>("block");
  if (!CS)
    return;

  // Only interested in _Unsafe compound statements.
  if (CS->getCompSafeZoneSpecifier() != SZ_Unsafe)
    return;

  // Count direct child statements.
  unsigned Count = 0;
  for (auto it = CS->body_begin(), end = CS->body_end(); it != end; ++it)
    ++Count;

  if (Count <= 3)
    return;

  SourceLocation Loc = CS->getBeginLoc();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "large '_Unsafe' block (%0 statements) should be extracted "
            "to a separate function")
      << Count;
}

} // namespace trustc
} // namespace tidy
} // namespace clang
