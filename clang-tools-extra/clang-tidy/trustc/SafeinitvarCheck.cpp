//===--- SafeinitvarCheck.cpp - clang-tidy --------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SafeinitvarCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Basic/Specifiers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void SafeinitvarCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      varDecl(unless(hasInitializer(anything()))).bind("uninit_var"),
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

void SafeinitvarCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *VD = Result.Nodes.getNodeAs<VarDecl>("uninit_var");
  if (!VD)
    return;

  if (isa<ParmVarDecl>(VD))
    return;
  if (VD->hasExternalStorage() || VD->isStaticLocal())
    return;

  SourceLocation Loc = VD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  DynTypedNode Node = DynTypedNode::create(*VD);
  if (!isInSafeZone(Node, *Result.Context))
    return;

  diag(Loc, "variable '%0' is not initialized in safe zone")
      << VD->getName();
}

} // namespace trustc
} // namespace tidy
} // namespace clang
