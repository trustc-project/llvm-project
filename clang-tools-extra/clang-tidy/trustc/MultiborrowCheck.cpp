//===--- MultiborrowCheck.cpp - clang-tidy --------------------------------===//

#include "MultiborrowCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void MultiborrowCheck::registerMatchers(MatchFinder *Finder) {
  // Match _Borrow-qualified pointer variables; check pointee in callback
  Finder->addMatcher(
      varDecl(hasBorrowType(), hasType(pointerType())).bind("borrow_ptr"),
      this);
}

static bool isMultiLevelBorrow(QualType QT) {
  while (QT->isPointerType()) {
    QT = QT->getPointeeType();
    if (QT.isBorrowQualified())
      return true;
  }
  return false;
}

void MultiborrowCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *VD = Result.Nodes.getNodeAs<VarDecl>("borrow_ptr");
  if (!VD)
    return;

  SourceLocation Loc = VD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  if (isMultiLevelBorrow(VD->getType()))
    diag(Loc, "multi-level '_Borrow' pointer is not allowed")
        << VD;
}

} // namespace trustc
} // namespace tidy
} // namespace clang
