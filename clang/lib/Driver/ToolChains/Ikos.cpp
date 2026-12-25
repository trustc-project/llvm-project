//===--- Ikos.cpp - TrustC IKOS verification tools ------------------------===//
//
// By szChen,NUDT. 2026
//
//===----------------------------------------------------------------------===//

#include "Ikos.h"
#include "TrustCTool.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Options.h"
#include "llvm/Option/ArgList.h"

using namespace clang::driver;
using namespace clang::driver::tools;
using namespace clang;
using namespace llvm::opt;

void ikos::Analyzer::ConstructJob(Compilation &C, const JobAction &JA,
                                  const InputInfo &Output,
                                  const InputInfoList &Inputs,
                                  const ArgList &Args,
                                  const char *LinkingOutput) const {
  std::string Ikos = findTrustCTool(getToolChain(), C.getDriver(),
                                    getShortName());

  ArgStringList CmdArgs;
  // TODO:more parameters for ikos
  CmdArgs.push_back("--rm-db");
  CmdArgs.push_back("-q");
  // Always emit the text report.
  CmdArgs.push_back("--format");
  CmdArgs.push_back("text");
  // Use a unique database for each verification job.
  std::string Database = C.getDriver().GetTemporaryPath("trustc-ikos", "db");
  if (Database.empty())
    return;
  CmdArgs.push_back("-o");
  CmdArgs.push_back(C.addTempFile(Args.MakeArgString(Database)));

  assert(Inputs.size() == 1 && "Unexpected number of inputs.");
  const InputInfo &Input = Inputs[0];
  assert(Input.isFilename() && "Invalid input.");
  CmdArgs.push_back(Input.getFilename());

  C.addCommand(std::make_unique<Command>(JA, *this, ResponseFileSupport::None(),
                                         Args.MakeArgString(Ikos), CmdArgs,
                                         Inputs, Output));
}
