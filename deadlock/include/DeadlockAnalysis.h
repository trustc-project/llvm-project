#ifndef DEADLOCK_ANALYSIS_H
#define DEADLOCK_ANALYSIS_H

#include "LocksetAnalysis.h"
#include "ThreadAnalysis.h"
#include "DeadlockDetector.h"
#include "llvm/IR/Module.h"
#include <string>
#include <vector>

namespace deadlock {

struct DeadlockAnalysisResult {
  std::vector<DeadlockCycle> Deadlocks;
  unsigned NumFunctionsAnalyzed;
  unsigned NumThreadsDiscovered;
  double AnalysisTimeMs;

  bool hasDeadlocks() const { return !Deadlocks.empty(); }

  std::string toString() const;
  std::string toJson() const;
};

class DeadlockAnalysis {
public:
  explicit DeadlockAnalysis(llvm::Module &M);

  DeadlockAnalysisResult run();

  void setDetectMustOnly(bool Val) { DetectMustOnly = Val; }
  void setVerbose(bool Val) { Verbose = Val; }
  void setMaxCycleLength(unsigned Val) { MaxCycleLength = Val; }

private:
  llvm::Module &Mod;
  bool DetectMustOnly = false;
  bool Verbose = false;
  unsigned MaxCycleLength = 10;

  DeadlockAnalysisResult analyzeModule();
};

} // namespace deadlock

#endif
