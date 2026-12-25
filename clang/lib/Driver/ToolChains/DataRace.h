//===--- DataRace.h - TrustC RaceChecker integration ------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_DATARACE_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_DATARACE_H

#include "clang/Driver/Tool.h"
#include "clang/Driver/ToolChain.h"

namespace clang {
namespace driver {
namespace tools {
namespace datarace {

/// Runs RaceChecker's dranalysis executable on C rewritten from a TrustC
/// source file by the -fverify=datarace branch.
class LLVM_LIBRARY_VISIBILITY Analyzer final : public Tool {
public:
  Analyzer(const ToolChain &TC)
      : Tool("datarace::Analyzer", "dranalysis", TC) {}

  bool hasIntegratedCPP() const override { return false; }
  bool isLinkJob() const override { return false; }

  void ConstructJob(Compilation &C, const JobAction &JA,
                    const InputInfo &Output, const InputInfoList &Inputs,
                    const llvm::opt::ArgList &TCArgs,
                    const char *LinkingOutput) const override;
};

} // namespace datarace
} // namespace tools
} // namespace driver
} // namespace clang

#endif // LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_DATARACE_H
