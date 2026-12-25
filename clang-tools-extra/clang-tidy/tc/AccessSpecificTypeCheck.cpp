//===--- AccessSpecificTypeCheck.cpp - clang-tidy -------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AccessSpecificTypeCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "llvm/ADT/SmallVector.h"

#include <algorithm>

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace tc {

void AccessSpecificTypeCheck::registerMatchers(MatchFinder *Finder) {
  for (auto TargetType : TargetTypes) {
    // Find store situations, avoid them when `CheckLoadOnly` is on.
    Finder->addMatcher(
        binaryOperator(
            hasOperatorName("="),
            hasLHS((memberExpr(hasType(asString(std::string(TargetType)))))))
            .bind("AvoidStore"),
        this);
    Finder->addMatcher(
        binaryOperator(
            hasOperatorName("="),
            hasLHS(hasDescendant(
                memberExpr(hasType(asString(std::string(TargetType))))
                    .bind("NestedStore")))),
        this);
    // Find specific function calls by function name to avoid.
    Finder->addMatcher(memberExpr(hasType(asString(std::string(TargetType))),
                                  hasAncestor(callExpr(callee(
                                      namedDecl(hasAnyName(AvoidCalls))))))
                           .bind("AvoidCall"),
                       this);
    // Find memberExpr compared with NULL in ifstmt.
    Finder->addMatcher(
        ifStmt(
            hasDescendant(
                cStyleCastExpr(hasType(asString(std::string("void *"))),
                               hasDescendant(integerLiteral(equals(0))))),
            hasDescendant(memberExpr(hasType(asString(std::string(TargetType))))
                              .bind("AvoidNull"))),
        this);
    // Avoid all warnings in specific functions.
    Finder->addMatcher(
        memberExpr(hasType(asString(std::string(TargetType))),
                   hasAncestor(functionDecl(hasAnyName(AvoidFuncs))))
            .bind("AvoidFunc"),
        this);
    // Find target type.
    Finder->addMatcher(memberExpr(hasType(asString(std::string(TargetType))))
                           .bind("TargetType"),
                       this);
  }
}

void AccessSpecificTypeCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *StoreTypeMember = Result.Nodes.getNodeAs<BinaryOperator>("AvoidStore");
  const auto *NestedStoreMember = Result.Nodes.getNodeAs<MemberExpr>("NestedStore");
  const auto *AvoidCallMember = Result.Nodes.getNodeAs<MemberExpr>("AvoidCall");
  const auto *AvoidNullMember = Result.Nodes.getNodeAs<MemberExpr>("AvoidNull");
  const auto *AvoidFuncMember = Result.Nodes.getNodeAs<MemberExpr>("AvoidFunc");
  const auto *TargetTypeMember = Result.Nodes.getNodeAs<MemberExpr>("TargetType");

  if (StoreTypeMember) {
    if (const auto *LHS = dyn_cast<MemberExpr>(StoreTypeMember->getLHS()))
      AvoidStoreMembers.push_back(LHS);
  }

  if (NestedStoreMember)
    AvoidStoreMembers.push_back(NestedStoreMember);

  if (AvoidCallMember)
    AvoidCallMembers.push_back(AvoidCallMember);

  if (AvoidNullMember)
    AvoidCallMembers.push_back(AvoidNullMember);

  if (AvoidFuncMember)
    AvoidCallMembers.push_back(AvoidFuncMember);

  if (TargetTypeMember) {
    std::string TypeName = TargetTypeMember->getType().getAsString();
    SourceLocation SL = TargetTypeMember->getSourceRange().getEnd();

    auto AvoidStoreResult =
        std::find(AvoidStoreMembers.begin(), AvoidStoreMembers.end(), TargetTypeMember);
    auto AvoidCallResult =
        std::find(AvoidCallMembers.begin(), AvoidCallMembers.end(), TargetTypeMember);

    if (CheckLoadOnly) {
      if (AvoidStoreResult == AvoidStoreMembers.end() &&
          AvoidCallResult == AvoidCallMembers.end()) {
        diag(SL, "Found access to a field with target type : " + TypeName,
             DiagnosticIDs::Warning);
      }
    } else {
      if (AvoidCallResult == AvoidCallMembers.end())
        diag(SL, "Found access to a field with target type : " + TypeName,
             DiagnosticIDs::Warning);
    }
  }
}

} // namespace tc
} // namespace tidy
} // namespace clang
