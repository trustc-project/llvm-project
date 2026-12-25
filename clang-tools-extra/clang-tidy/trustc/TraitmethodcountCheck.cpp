//===--- TraitmethodcountCheck.cpp - clang-tidy ---------------------------===//

#include "TraitmethodcountCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void TraitmethodcountCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      traitDecl().bind("trait"),
      this);
}

void TraitmethodcountCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *TD = Result.Nodes.getNodeAs<TraitDecl>("trait");
  if (!TD)
    return;

  unsigned Count = 0;
  for (auto it = TD->field_begin(), end = TD->field_end(); it != end; ++it)
    ++Count;

  if (Count <= 5)
    return;

  SourceLocation Loc = TD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "_Trait has %0 methods; consider splitting into smaller traits")
      << Count;
}

} // namespace trustc
} // namespace tidy
} // namespace clang
