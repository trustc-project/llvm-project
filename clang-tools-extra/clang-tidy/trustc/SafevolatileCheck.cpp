//===--- SafevolatileCheck.cpp - clang-tidy -------------------------------===//

#include "SafevolatileCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafevolatileCheck::registerMatchers(MatchFinder *Finder) {
  // Match volatile-qualified variable declarations inside _Safe { } blocks.
  Finder->addMatcher(
      varDecl(hasType(isVolatileQualified()),
              hasAncestor(safeStmt(isSafeZone())))
          .bind("safe_volatile"),
      this);

  // Match volatile-qualified variable declarations inside _Safe function
  // bodies, excluding nested _Unsafe { } blocks.
  Finder->addMatcher(
      varDecl(hasType(isVolatileQualified()),
              hasAncestor(functionDecl(hasSafeZone())),
              unless(hasAncestor(safeStmt(isUnsafeZone()))))
          .bind("safe_volatile"),
      this);
}

void SafevolatileCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *VD = Result.Nodes.getNodeAs<VarDecl>("safe_volatile");
  if (!VD)
    return;

  // Skip function parameters — they are declared by the caller.
  if (isa<ParmVarDecl>(VD))
    return;

  SourceLocation Loc = VD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "'volatile' variable in safe zone should be documented");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
