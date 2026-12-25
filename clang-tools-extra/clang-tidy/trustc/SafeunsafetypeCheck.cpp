//===--- SafeunsafetypeCheck.cpp - clang-tidy -----------------------------===//

#include "SafeunsafetypeCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"
#include "llvm/ADT/SmallPtrSet.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafeunsafetypeCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      functionDecl(hasSafeZone()).bind("safe_func"),
      this);
}

/// Whether the type is unsafe for a _Safe signature. The definition is
/// recursive: a raw pointer is unsafe, a union is unsafe, and a record that
/// contains an unsafe field is unsafe as well.
static bool isUnsafeType(QualType QT,
                         llvm::SmallPtrSetImpl<const RecordDecl *> &Visited,
                         unsigned Depth) {
  if (QT.isNull() || Depth > 4)
    return false;

  QT = QT.getCanonicalType();

  // _Owned and _Borrow pointers are safe.
  if (QT.isOwnedQualified() || QT.isBorrowQualified())
    return false;

  // Raw pointers are unsafe.
  if (QT->isPointerType())
    return true;

  if (const auto *RT = QT->getAs<RecordType>()) {
    const RecordDecl *RD = RT->getDecl();
    if (!RD)
      return false;
    // Union types are unsafe.
    if (RD->isUnion())
      return true;
    // An incomplete type hides its fields; do not guess.
    if (!RD->isCompleteDefinition())
      return false;
    // Break cycles such as a node that points to itself.
    if (!Visited.insert(RD).second)
      return false;
    for (const FieldDecl *Field : RD->fields())
      if (isUnsafeType(Field->getType(), Visited, Depth + 1))
        return true;
  }

  return false;
}

static bool isUnsafeType(QualType QT) {
  llvm::SmallPtrSet<const RecordDecl *, 8> Visited;
  return isUnsafeType(QT, Visited, 0);
}

void SafeunsafetypeCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *FD = Result.Nodes.getNodeAs<FunctionDecl>("safe_func");
  if (!FD)
    return;

  SourceLocation Loc = FD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  // Check return type
  QualType RetTy = FD->getReturnType();
  if (isUnsafeType(RetTy)) {
    diag(Loc, "'_Safe' function return type is unsafe type '%0'")
        << RetTy.getAsString();
    return;
  }

  // Check parameter types
  for (const auto *PD : FD->parameters()) {
    if (isUnsafeType(PD->getType())) {
      diag(PD->getLocation(),
           "'_Safe' function parameter has unsafe type '%0'")
          << PD->getType().getAsString();
    }
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
