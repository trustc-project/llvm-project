//===--- SafenoincdecCheck.cpp - clang-tidy -------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SafenoincdecCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafenoincdecCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")))
          .bind("incdec"),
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

void SafenoincdecCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *Op = Result.Nodes.getNodeAs<UnaryOperator>("incdec");
  if (!Op)
    return;

  SourceLocation Loc = Op->getOperatorLoc();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  DynTypedNode Node = DynTypedNode::create(*Op);
  if (!isInSafeZone(Node, *Result.Context))
    return;

  if (Op->isIncrementOp())
    diag(Loc, "'++' operator is not allowed in safe zone");
  else
    diag(Loc, "'--' operator is not allowed in safe zone");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
