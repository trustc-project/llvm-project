//===--- DestructorextraparamsCheck.cpp - clang-tidy ----------------------===//

#include "DestructorextraparamsCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void DestructorextraparamsCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      tcMethodDecl(isTCDestructor()).bind("destructor"),
      this);
}

void DestructorextraparamsCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *MD = Result.Nodes.getNodeAs<TCMethodDecl>("destructor");
  if (!MD)
    return;

  // TC destructors should only have the 'this' parameter.
  if (MD->param_size() <= 1)
    return;

  SourceLocation Loc = MD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "TC destructor should not have extra parameters beyond 'this'");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
