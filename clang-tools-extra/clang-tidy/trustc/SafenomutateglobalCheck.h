//===--- SafenomutateglobalCheck.h - clang-tidy -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TRUSTC_SAFENOMUTATEGLOBALCHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TRUSTC_SAFENOMUTATEGLOBALCHECK_H

#include "../ClangTidyCheck.h"

namespace clang {
namespace tidy {
namespace trustc {

/// Warns about writes to global variables from a safe region.
///
/// For the user-facing documentation see:
/// http://clang.llvm.org/extra/clang-tidy/checks/trustc/safenomutateglobal.html
class SafenomutateglobalCheck : public ClangTidyCheck {
public:
  SafenomutateglobalCheck(StringRef Name, ClangTidyContext *Context)
      : ClangTidyCheck(Name, Context) {}
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
};

} // namespace trustc
} // namespace tidy
} // namespace clang

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_TRUSTC_SAFENOMUTATEGLOBALCHECK_H
