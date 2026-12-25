#include "DeadlockAnalysis.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"

using namespace llvm;

namespace {
struct DeadlockAnalysisPass : public PassInfoMixin<DeadlockAnalysisPass> {
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &MAM) {
    outs() << "=== TrustC Deadlock Detection Pass ===\n";
    outs() << "Module: " << M.getName() << "\n\n";

    deadlock::DeadlockAnalysis DA(M);
    auto Result = DA.run();

    outs() << Result.toString();

    if (Result.hasDeadlocks()) {
      outs() << "\nWARNING: Deadlock(s) detected!\n";
    }

    return PreservedAnalyses::all();
  }
};
} // namespace

static void registerDeadlockPass(PassBuilder &PB) {
  PB.registerPipelineParsingCallback(
    [](StringRef Name, ModulePassManager &MPM,
       ArrayRef<PassBuilder::PipelineElement>) {
      if (Name == "trustc-deadlock-detection") {
        MPM.addPass(DeadlockAnalysisPass());
        return true;
      }
      return false;
    });
}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
  return {
    LLVM_PLUGIN_API_VERSION,
    "TrustC-Deadlock-Detection",
    LLVM_VERSION_STRING,
    registerDeadlockPass
  };
}
