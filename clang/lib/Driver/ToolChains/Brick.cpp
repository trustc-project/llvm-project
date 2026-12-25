//===--- Brick.cpp - TrustC BRICK verification tool -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Brick.h"
#include "TrustCTool.h"
#include "clang/Driver/Compilation.h"
#include "llvm/Option/ArgList.h"

using namespace clang;
using namespace clang::driver;
using namespace clang::driver::tools;
using namespace llvm::opt;

void brick::Analyzer::ConstructJob(Compilation &C, const JobAction &JA,
                                   const InputInfo &Output,
                                   const InputInfoList &Inputs,
                                   const ArgList &Args,
                                   const char *LinkingOutput) const {
  std::string Brick = findTrustCTool(getToolChain(), C.getDriver(),
                                     getShortName());

  assert(Inputs.size() == 1 && "Unexpected number of inputs.");
  const InputInfo &Input = Inputs[0];
  assert(Input.isFilename() && "Invalid input.");

  ArgStringList CmdArgs;
  CmdArgs.push_back("-l");
  CmdArgs.push_back("llvm");
  CmdArgs.push_back("-f");
  CmdArgs.push_back(Input.getFilename());
  CmdArgs.push_back("-a");
  CmdArgs.push_back("assert");

  C.addCommand(std::make_unique<Command>(JA, *this, ResponseFileSupport::None(),
                                         Args.MakeArgString(Brick), CmdArgs,
                                         Inputs, Output));
}
