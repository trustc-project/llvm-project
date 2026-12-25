//===--- SaferecursionCheck.cpp - clang-tidy ------------------------------===//

#include "SaferecursionCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

namespace {

/// Visitor to detect direct recursion: a function calling itself.
class RecursionDetector
    : public RecursiveASTVisitor<RecursionDetector> {
public:
  explicit RecursionDetector(const FunctionDecl *Target) : Target(Target) {}

  bool VisitCallExpr(CallExpr *CE) {
    if (const FunctionDecl *Callee = CE->getDirectCallee()) {
      if (Callee->getCanonicalDecl() == Target->getCanonicalDecl()) {
        FoundRecursion = true;
        return false; // stop traversal
      }
    }
    return true;
  }

  bool foundRecursion() const { return FoundRecursion; }

private:
  const FunctionDecl *Target;
  bool FoundRecursion = false;
};

} // namespace

void SaferecursionCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      functionDecl(hasSafeZone()).bind("safe_func"),
      this);
}

void SaferecursionCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *FD = Result.Nodes.getNodeAs<FunctionDecl>("safe_func");
  if (!FD)
    return;

  // Only check function definitions.
  if (!FD->isThisDeclarationADefinition())
    return;

  SourceLocation Loc = FD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  // Detect direct self-recursion.
  RecursionDetector Detector(FD);
  Detector.TraverseDecl(const_cast<FunctionDecl *>(FD));

  if (Detector.foundRecursion())
    diag(Loc, "recursion in '_Safe' function may cause stack overflow");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
