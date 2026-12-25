//===--- NoptrextmethodCheck.cpp - clang-tidy -----------------------------===//

#include "NoptrextmethodCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void NoptrextmethodCheck::registerMatchers(MatchFinder *Finder) {
  // Match all TC method declarations.  We check the extended type in the
  // callback because we need to look through typedefs to determine whether
  // the underlying (canonical) type is a pointer.
  Finder->addMatcher(
      tcMethodDecl().bind("tc_method"),
      this);
}

void NoptrextmethodCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *MD = Result.Nodes.getNodeAs<TCMethodDecl>("tc_method");
  if (!MD)
    return;

  QualType ExtendedTy = MD->getExtendedType();
  if (ExtendedTy.isNull())
    return;

  // Strip typedefs and check the canonical type.
  if (!ExtendedTy.getCanonicalType()->isPointerType())
    return;

  SourceLocation Loc = MD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "member function cannot be defined for pointer type");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
