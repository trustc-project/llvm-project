//===--- DataRace.cpp - TrustC RaceChecker integration -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "DataRace.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Options.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Option/ArgList.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"

using namespace clang;
using namespace clang::driver;
using namespace clang::driver::tools;
using namespace llvm;
using namespace llvm::opt;

static std::string findDataRaceAnalyzer(const ToolChain &TC) {
  // Installed TrustC distributions keep RaceChecker under libexec.
  SmallString<256> InstalledTool(TC.getDriver().getInstalledDir());
  sys::path::remove_filename(InstalledTool);
  sys::path::append(InstalledTool, "libexec", "trustc", "dranalysis");
  if (sys::fs::can_execute(InstalledTool))
    return std::string(InstalledTool);

  // Support the local TrustC checkout layout used by build/bin/clang:
  //
  //   llvm-project/build/bin/clang
  //   llvm-project/racechecker/src/cbmc/dranalysis
  SmallString<256> CheckoutTool(TC.getDriver().getInstalledDir());
  sys::path::remove_filename(CheckoutTool);
  sys::path::append(CheckoutTool, "..", "racechecker", "src", "cbmc");
  sys::path::append(CheckoutTool, "dranalysis");
  sys::path::remove_dots(CheckoutTool, /*remove_dot_dot=*/true);
  if (sys::fs::can_execute(CheckoutTool))
    return std::string(CheckoutTool);

  return TC.GetProgramPath("dranalysis");
}

void datarace::Analyzer::ConstructJob(Compilation &C, const JobAction &JA,
                                      const InputInfo &Output,
                                      const InputInfoList &Inputs,
                                      const ArgList &Args,
                                      const char *LinkingOutput) const {
  assert(Inputs.size() == 1 && Inputs[0].isFilename() &&
         "RaceChecker takes exactly one source input");

  ArgStringList CmdArgs;
  // RaceChecker settings are deliberately internal defaults. Users select the
  // analysis only through -fverify=datarace.
  CmdArgs.push_back("--unwind");
  CmdArgs.push_back("2");

  // Keep RaceChecker's preprocessing view aligned with the normal compiler
  // for the common macro and include-path options it understands.
  Args.AddAllArgs(CmdArgs, options::OPT_D);
  Args.AddAllArgs(CmdArgs, options::OPT_U);
  Args.AddAllArgs(CmdArgs, options::OPT_I);

  CmdArgs.push_back(Inputs[0].getFilename());

  std::string Executable = findDataRaceAnalyzer(getToolChain());
  C.addCommand(std::make_unique<Command>(JA, *this, ResponseFileSupport::None(),
                                         Args.MakeArgString(Executable),
                                         CmdArgs, Inputs, Output));
}
