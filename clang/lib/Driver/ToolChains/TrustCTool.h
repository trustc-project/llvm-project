//===--- TrustCTool.h - Locate TrustC external tools ------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_TRUSTCTOOL_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_TRUSTCTOOL_H

#include "clang/Driver/Driver.h"
#include "clang/Driver/ToolChain.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"

namespace clang {
namespace driver {
namespace tools {

/// Locate a TrustC external tool (ikos, brick).
///
/// Prefer the copy installed next to the compiler: clang and the TrustC tools
/// share the same bin directory, so an installed clang uses its own tools
/// without requiring that directory to be on PATH. Fall back to the regular
/// -B/PATH search otherwise.
inline std::string findTrustCTool(const ToolChain &TC, const Driver &D,
                                  const char *Name) {
  const char *Dir = D.getInstalledDir();
  if (Dir && *Dir) {
    llvm::SmallString<128> Path(Dir);
    llvm::sys::path::append(Path, Name);
    if (llvm::sys::fs::can_execute(Path))
      return std::string(Path.str());
  }
  return TC.GetProgramPath(Name);
}

} // end namespace tools
} // end namespace driver
} // end namespace clang

#endif // LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_TRUSTCTOOL_H
