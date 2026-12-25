//===--- DeadlockDetector.cpp - TrustC deadlock detection tool -------------===//
//
// By szChen,NUDT. 2026
//
//===----------------------------------------------------------------------===//

#include "DeadlockDetector.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Options.h"
#include "llvm/Option/ArgList.h"

using namespace clang::driver;
using namespace clang::driver::tools;
using namespace clang;
using namespace llvm::opt;

void deadlock::Analyzer::ConstructJob(Compilation &C, const JobAction &JA,
                                      const InputInfo &Output,
                                      const InputInfoList &Inputs,
                                      const ArgList &Args,
                                      const char *LinkingOutput) const {
  std::string DeadlockDetector = getToolChain().GetProgramPath(getShortName());

  ArgStringList CmdArgs;

  // Add input file
  assert(Inputs.size() == 1 && "Unexpected number of inputs.");
  const InputInfo &Input = Inputs[0];
  assert(Input.isFilename() && "Invalid input.");
  CmdArgs.push_back("-input");
  CmdArgs.push_back(Input.getFilename());

  // Pass through deadlock detector specific options if available
  if (Arg *A = Args.getLastArg(options::OPT_fverify_deadlock_output_EQ)) {
    CmdArgs.push_back("-output");
    CmdArgs.push_back(A->getValue());
  }

  if (Args.hasArg(options::OPT_fverify_deadlock_json))
    CmdArgs.push_back("-json");

  if (Args.hasArg(options::OPT_fverify_deadlock_verbose))
    CmdArgs.push_back("-verbose");

  if (Args.hasArg(options::OPT_fverify_deadlock_must_only))
    CmdArgs.push_back("-must-only");

  if (Arg *A = Args.getLastArg(options::OPT_fverify_deadlock_max_cycle_length_EQ)) {
    CmdArgs.push_back("-max-cycle-length");
    CmdArgs.push_back(A->getValue());
  }

  C.addCommand(std::make_unique<Command>(JA, *this, ResponseFileSupport::None(),
                                         Args.MakeArgString(DeadlockDetector),
                                         CmdArgs, Inputs, Output));
}
