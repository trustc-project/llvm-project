//===--- Brick.h - TrustC BRICK verification tool ---------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_BRICK_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_BRICK_H

#include "clang/Driver/Tool.h"
#include "clang/Driver/ToolChain.h"

namespace clang {
namespace driver {
namespace tools {
namespace brick {

/// Runs BRICK's bounded reachability analysis on LLVM IR produced from the
/// ACSL-parsed TrustC source. Terminal tool for -fverify=all/bmc.
class LLVM_LIBRARY_VISIBILITY Analyzer : public Tool {
public:
  Analyzer(const ToolChain &TC) : Tool("brick::Analyzer", "brick", TC) {}

  bool hasIntegratedCPP() const override { return false; }
  bool isLinkJob() const override { return false; }

  void ConstructJob(Compilation &C, const JobAction &JA,
                    const InputInfo &Output, const InputInfoList &Inputs,
                    const llvm::opt::ArgList &TCArgs,
                    const char *LinkingOutput) const override;
};

} // end namespace brick
} // end namespace tools
} // end namespace driver
} // end namespace clang

#endif // LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_BRICK_H
