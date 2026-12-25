//===--- SafenomutateglobalCheck.cpp - clang-tidy -------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SafenomutateglobalCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafenomutateglobalCheck::registerMatchers(MatchFinder *Finder) {
  // Assignment to global variable
  Finder->addMatcher(
      binaryOperator(isAssignmentOperator(),
        hasLHS(declRefExpr(to(varDecl(hasGlobalStorage())))))
          .bind("assign_global"),
      this);

  // Increment/decrement of global variable
  Finder->addMatcher(
      unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")),
        hasUnaryOperand(declRefExpr(to(varDecl(hasGlobalStorage())))))
          .bind("incdec_global"),
      this);
}

static bool isInSafeZone(const DynTypedNode &Node, ASTContext &Ctx) {
  auto Parents = Ctx.getParents(Node);
  while (!Parents.empty()) {
    const auto &Parent = Parents[0];

    if (const auto *CS = Parent.get<CompoundStmt>()) {
      SafeZoneSpecifier sz = CS->getCompSafeZoneSpecifier();
      if (sz == SZ_Unsafe)
        return false;
      if (sz == SZ_Safe)
        return true;
    }

    if (const auto *FD = Parent.get<FunctionDecl>()) {
      SafeZoneSpecifier sz = FD->getSafeZoneSpecifier();
      if (sz == SZ_Unsafe)
        return false;
      if (sz == SZ_Safe)
        return true;
      return false;
    }

    Parents = Ctx.getParents(Parent);
  }
  return false;
}

void SafenomutateglobalCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *BO = Result.Nodes.getNodeAs<BinaryOperator>("assign_global");
  if (BO) {
    SourceLocation Loc = BO->getOperatorLoc();
    if (Loc.isValid() &&
        !Result.Context->getSourceManager().isInSystemHeader(Loc)) {
      DynTypedNode Node = DynTypedNode::create(*BO);
      if (isInSafeZone(Node, *Result.Context))
        diag(Loc, "modifying global variable is not allowed in safe zone");
    }
    return;
  }

  const auto *UO = Result.Nodes.getNodeAs<UnaryOperator>("incdec_global");
  if (UO) {
    SourceLocation Loc = UO->getOperatorLoc();
    if (Loc.isValid() &&
        !Result.Context->getSourceManager().isInSystemHeader(Loc)) {
      DynTypedNode Node = DynTypedNode::create(*UO);
      if (isInSafeZone(Node, *Result.Context))
        diag(Loc, "modifying global variable is not allowed in safe zone");
    }
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
