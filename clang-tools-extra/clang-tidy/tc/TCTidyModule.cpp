//===------- TCTidyModule.cpp - clang-tidy -----------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "../ClangTidy.h"
#include "../ClangTidyModule.h"
#include "../ClangTidyModuleRegistry.h"
#include "AccessSpecificTypeCheck.h"
#include "AddNewFieldCheck.h"
#include "ExplicitCastCheck.h"

namespace clang {
namespace tidy {
namespace tc {

class TCModule : public ClangTidyModule {
public:
  void addCheckFactories(ClangTidyCheckFactories &CheckFactories) override {
    CheckFactories.registerCheck<AccessSpecificTypeCheck>(
        "tc-access-specific-type");
    CheckFactories.registerCheck<AddNewFieldCheck>(
        "tc-add-new-field");
    CheckFactories.registerCheck<ExplicitCastCheck>(
        "tc-explicit-cast");
  }
};

// Register the TCModule using this statically initialized variable.
static ClangTidyModuleRegistry::Add<TCModule> X("tc-module",
                                                  "Add TC checks.");

} // namespace tc

// This anchor is used to force the linker to link in the generated object file
// and thus register the TCModule.
volatile int TCModuleAnchorSource = 0;

} // namespace tidy
} // namespace clang
