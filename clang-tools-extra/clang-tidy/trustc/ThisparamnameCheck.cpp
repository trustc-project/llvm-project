//===--- ThisparamnameCheck.cpp - clang-tidy ------------------------------===//

#include "ThisparamnameCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void ThisparamnameCheck::registerMatchers(MatchFinder *Finder) {
  // Match all TC method declarations.  We check in the callback whether
  // the first parameter's type matches the extended type (indicating a
  // potential instance method) but is not named 'this'.
  Finder->addMatcher(
      tcMethodDecl().bind("tc_method"),
      this);
}

/// Check whether type T is compatible with the extended type ET.
/// Handles value-match (T == ET) and pointer-match (T == ET* / T == const ET*).
static bool typeMatchesExtendedType(QualType T, QualType ET) {
  QualType CT = T.getCanonicalType();
  QualType CET = ET.getCanonicalType();

  // Direct match: T == ET (e.g. 'int' vs 'int')
  if (CT == CET)
    return true;

  // Pointer match: T == ET* or T == const ET*
  if (CT->isPointerType()) {
    QualType Pointee = CT->getAs<PointerType>()->getPointeeType()
                           .getCanonicalType();
    // Strip top-level const from the pointee for comparison.
    if (Pointee.isConstQualified())
      Pointee = Pointee.getUnqualifiedType();
    if (Pointee == CET)
      return true;
  }

  return false;
}

void ThisparamnameCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *MD = Result.Nodes.getNodeAs<TCMethodDecl>("tc_method");
  if (!MD)
    return;

  // Already has a recognized 'this' parameter.
  if (MD->getHasThisParam())
    return;

  QualType ExtendedTy = MD->getExtendedType();
  if (ExtendedTy.isNull())
    return;

  // Static methods don't need a 'this' parameter.
  if (MD->param_size() == 0)
    return;

  const ParmVarDecl *FirstParam = MD->getParamDecl(0);
  if (!FirstParam)
    return;

  if (!typeMatchesExtendedType(FirstParam->getType(), ExtendedTy))
    return;

  SourceLocation Loc = MD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "first parameter type matches the extended type; "
            "consider naming it 'this' to make it an instance method");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
