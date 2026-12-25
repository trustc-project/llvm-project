//===--- Ikos.h - TrustC IKOS verification tools ----------------*- C++ -*-===//
//
// By szChen,NUDT. 2026
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_IKOS_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_IKOS_H

#include "clang/Driver/Tool.h"
#include "clang/Driver/ToolChain.h"

namespace clang {
namespace driver {
namespace tools {
namespace ikos {

/// Runs the ikos analyzer on LLVM IR produced from the parsed TrustC source.
/// Terminal tool for the -fverify=all/interval verification branch.
class LLVM_LIBRARY_VISIBILITY Analyzer : public Tool {
public:
  Analyzer(const ToolChain &TC) : Tool("ikos::Analyzer", "ikos", TC) {}

  bool hasIntegratedCPP() const override { return false; }
  bool isLinkJob() const override { return false; }

  void ConstructJob(Compilation &C, const JobAction &JA,
                    const InputInfo &Output, const InputInfoList &Inputs,
                    const llvm::opt::ArgList &TCArgs,
                    const char *LinkingOutput) const override;
};

} // end namespace ikos
} // end namespace tools
} // end namespace driver
} // end namespace clang

#endif // LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_IKOS_H
