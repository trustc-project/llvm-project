//===--- NonnullcompareCheck.cpp - clang-tidy -----------------------------===//

#include "NonnullcompareCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Expr.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/LLVM.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void NonnullcompareCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      binaryOperator(hasAnyOperatorName("==", "!=")).bind("cmp"),
      this);
}

static bool isNullConstant(const Expr *E, ASTContext &Ctx) {
  return E && E->isNullPointerConstant(Ctx, Expr::NPC_ValueDependentIsNull);
}

void NonnullcompareCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *BO = Result.Nodes.getNodeAs<BinaryOperator>("cmp");
  if (!BO)
    return;

  const Expr *Operand = nullptr;
  if (isNullConstant(BO->getLHS(), *Result.Context))
    Operand = BO->getRHS();
  else if (isNullConstant(BO->getRHS(), *Result.Context))
    Operand = BO->getLHS();
  if (!Operand)
    return;

  SourceLocation Loc = BO->getOperatorLoc();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  QualType OperandTy = Operand->getType();
  if (OperandTy.isNull())
    return;

  llvm::Optional<NullabilityKind> Kind =
      OperandTy->getNullability(*Result.Context);
  if (!Kind || *Kind != NullabilityKind::NonNull)
    return;

  diag(Loc, "pointer declared '_Nonnull' is compared against null; the "
            "comparison is always %0")
      << (BO->getOpcode() == BO_NE ? "true" : "false");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
