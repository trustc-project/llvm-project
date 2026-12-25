//===--- AccessSpecificTypeCheck.h - clang-tidy -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TC_ACCESSSPECIFICTYPECHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TC_ACCESSSPECIFICTYPECHECK_H

#include "../ClangTidyCheck.h"
#include "llvm/ADT/SmallVector.h"

namespace clang {
namespace tidy {
namespace tc {

/// This check is to give warning when access target
/// types, which are writing in config file.
///
/// For the user-facing documentation see:
/// http://clang.llvm.org/extra/clang-tidy/checks/tc/access-specific-type.html
class AccessSpecificTypeCheck : public ClangTidyCheck {
public:
  AccessSpecificTypeCheck(StringRef Name, ClangTidyContext *Context)
      : ClangTidyCheck(Name, Context),
        TargetTypeList(Options.get("TargetTypes", "TEMP_FAILURE_RETRY")),
        AvoidCallList(Options.get("AvoidCalls", "TEMP_FAILURE_RETRY")),
        AvoidFuncList(Options.get("AvoidFuncs", "TEMP_FAILURE_RETRY")),
        CheckLoadOnly(Options.get("CheckLoadOnly", false)) {
    StringRef(TargetTypeList).split(TargetTypes, ",", -1, false);
    StringRef(AvoidCallList).split(AvoidCalls, ",", -1, false);
    StringRef(AvoidFuncList).split(AvoidFuncs, ",", -1, false);
  }
  void storeOptions(ClangTidyOptions::OptionMap &Opts) {
    Options.store(Opts, "TargetTypes", TargetTypeList);
    Options.store(Opts, "AvoidCalls", AvoidCallList);
    Options.store(Opts, "AvoidFuncs", AvoidFuncList);
    Options.store(Opts, "CheckLoadOnly", CheckLoadOnly);
  }
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
private:
  const StringRef TargetTypeList;
  SmallVector<StringRef, 5> TargetTypes;
  const StringRef AvoidCallList;
  SmallVector<StringRef, 5> AvoidCalls;
  const StringRef AvoidFuncList;
  SmallVector<StringRef, 5> AvoidFuncs;
  const bool CheckLoadOnly;
  SmallVector<const Expr *, 6> AvoidStoreMembers;
  SmallVector<const Expr *, 6> AvoidCallMembers;
};

} // namespace tc
} // namespace tidy
} // namespace clang

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TC_ACCESSSPECIFICTYPECHECK_H
