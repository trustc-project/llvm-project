//===--- SafenogotoCheck.cpp - clang-tidy ---------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SafenogotoCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafenogotoCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(gotoStmt().bind("goto"), this);
  Finder->addMatcher(labelStmt().bind("label"), this);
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
      // SZ_None: not in safe zone, stop checking
      return false;
    }

    Parents = Ctx.getParents(Parent);
  }
  return false;
}

void SafenogotoCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *Goto = Result.Nodes.getNodeAs<GotoStmt>("goto");
  if (Goto) {
    DynTypedNode Node = DynTypedNode::create(*Goto);
    if (isInSafeZone(Node, *Result.Context)) {
      SourceLocation Loc = Goto->getGotoLoc();
      if (Loc.isValid() &&
          !Result.Context->getSourceManager().isInSystemHeader(Loc))
        diag(Loc, "'goto' is not allowed in safe zone");
    }
    return;
  }

  const auto *Label = Result.Nodes.getNodeAs<LabelStmt>("label");
  if (Label) {
    DynTypedNode Node = DynTypedNode::create(*Label);
    if (isInSafeZone(Node, *Result.Context)) {
      SourceLocation Loc = Label->getIdentLoc();
      if (Loc.isValid() &&
          !Result.Context->getSourceManager().isInSystemHeader(Loc))
        diag(Loc, "label is not allowed in safe zone");
    }
    return;
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
