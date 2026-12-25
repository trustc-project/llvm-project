//===--- BasictypeextmethodCheck.cpp - clang-tidy -------------------------===//

#include "BasictypeextmethodCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "llvm/ADT/MapVector.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

/// A builtin type needs at least this many extension methods in one
/// translation unit before organizing them into a _Trait is suggested.
static const unsigned MinMethodsPerType = 3;

void BasictypeextmethodCheck::registerMatchers(MatchFinder *Finder) {
  // The rule is about a count, so it is evaluated once per translation unit
  // instead of once per method.
  Finder->addMatcher(translationUnitDecl().bind("tu"), this);
}

void BasictypeextmethodCheck::check(const MatchFinder::MatchResult &Result) {
  if (!Result.Nodes.getNodeAs<TranslationUnitDecl>("tu"))
    return;

  const SourceManager &SM = *Result.SourceManager;
  llvm::MapVector<QualType, SmallVector<const TCMethodDecl *, 4>> ByType;

  for (const Decl *D : Result.Context->getTranslationUnitDecl()->decls()) {
    const auto *MD = dyn_cast<TCMethodDecl>(D);
    if (!MD)
      continue;

    QualType ET = MD->getExtendedType();
    if (ET.isNull())
      continue;

    // ExtendedType for builtin types goes through an implicit __-prefixed
    // record, so the canonical type is what decides.
    QualType Canonical = ET.getCanonicalType();
    if (!Canonical->isBuiltinType())
      continue;

    SourceLocation Loc = MD->getLocation();
    if (Loc.isInvalid() || SM.isInSystemHeader(Loc))
      continue;

    ByType[Canonical].push_back(MD);
  }

  for (const auto &Entry : ByType) {
    if (Entry.second.size() < MinMethodsPerType)
      continue;
    for (const TCMethodDecl *MD : Entry.second)
      diag(MD->getLocation(),
           "consider organizing basic type member functions into a _Trait");
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
