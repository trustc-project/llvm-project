//===--- NocvmethodCheck.cpp - clang-tidy ---------------------------------===//

#include "NocvmethodCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void NocvmethodCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      tcMethodDecl().bind("tc_method"),
      this);
}

void NocvmethodCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *MD = Result.Nodes.getNodeAs<TCMethodDecl>("tc_method");
  if (!MD)
    return;

  QualType ExtendedTy = MD->getExtendedType();
  if (ExtendedTy.isConstQualified() || ExtendedTy.isVolatileQualified()) {
    SourceLocation Loc = MD->getLocation();
    if (Loc.isValid() &&
        !Result.Context->getSourceManager().isInSystemHeader(Loc))
      diag(Loc, "member function cannot be defined for cv-qualified type");
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
