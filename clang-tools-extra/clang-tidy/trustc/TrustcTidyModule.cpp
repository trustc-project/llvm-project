//===------- TrustcTidyModule.cpp - clang-tidy --------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "../ClangTidy.h"
#include "../ClangTidyModule.h"
#include "../ClangTidyModuleRegistry.h"
#include "AsyncnoawaitCheck.h"
#include "BasictypeextmethodCheck.h"
#include "DestructorextraparamsCheck.h"
#include "DiscardedawaitCheck.h"
#include "GenericnamingCheck.h"
#include "GenericunusedparamCheck.h"
#include "MultiborrowCheck.h"
#include "NocvmethodCheck.h"
#include "NonnullcompareCheck.h"
#include "NoptrextmethodCheck.h"
#include "SafeinitvarCheck.h"
#include "SafenogotoCheck.h"
#include "SafenoincdecCheck.h"
#include "SafenomutateglobalCheck.h"
#include "SaferecursionCheck.h"
#include "SafeunsafetypeCheck.h"
#include "SafevolatileCheck.h"
#include "ThisparamnameCheck.h"
#include "TraitmethodcountCheck.h"
#include "UnsafeblocksizeCheck.h"
using namespace clang::ast_matchers;

namespace clang::tidy {
namespace trustc {

class TrustcModule : public ClangTidyModule {
public:
  void addCheckFactories(ClangTidyCheckFactories &CheckFactories) override {
    CheckFactories.registerCheck<AsyncnoawaitCheck>(
        "trustc-asyncnoawait");
    CheckFactories.registerCheck<BasictypeextmethodCheck>(
        "trustc-basictypeextmethod");
    CheckFactories.registerCheck<DestructorextraparamsCheck>(
        "trustc-destructorextraparams");
    CheckFactories.registerCheck<DiscardedawaitCheck>(
        "trustc-discardedawait");
    CheckFactories.registerCheck<GenericnamingCheck>(
        "trustc-genericnaming");
    CheckFactories.registerCheck<GenericunusedparamCheck>(
        "trustc-genericunusedparam");
    CheckFactories.registerCheck<MultiborrowCheck>(
        "trustc-multiborrow");
    CheckFactories.registerCheck<NocvmethodCheck>(
        "trustc-nocvmethod");
    CheckFactories.registerCheck<NonnullcompareCheck>(
        "trustc-nonnullcompare");
    CheckFactories.registerCheck<NoptrextmethodCheck>(
        "trustc-noptrextmethod");
    CheckFactories.registerCheck<SafeinitvarCheck>(
        "trustc-safeinitvar");
    CheckFactories.registerCheck<SafenogotoCheck>(
        "trustc-safenogoto");
    CheckFactories.registerCheck<SafenoincdecCheck>(
        "trustc-safenoincdec");
    CheckFactories.registerCheck<SafenomutateglobalCheck>(
        "trustc-safenomutateglobal");
    CheckFactories.registerCheck<SaferecursionCheck>(
        "trustc-saferecursion");
    CheckFactories.registerCheck<SafeunsafetypeCheck>(
        "trustc-safeunsafetype");
    CheckFactories.registerCheck<SafevolatileCheck>(
        "trustc-safevolatile");
    CheckFactories.registerCheck<ThisparamnameCheck>(
        "trustc-thisparamname");
    CheckFactories.registerCheck<TraitmethodcountCheck>(
        "trustc-traitmethodcount");
    CheckFactories.registerCheck<UnsafeblocksizeCheck>(
        "trustc-unsafeblocksize");
  }
};

// Register the TrustcModule using this statically initialized variable.
static ClangTidyModuleRegistry::Add<TrustcModule> X("trustc-module",
                                                      "Add trustc checks.");

} // namespace trustc

// This anchor is used to force the linker to link in the generated object file
// and thus register the TrustcModule.
volatile int TrustcModuleAnchorSource = 0;

} // namespace clang::tidy