#include "DeadlockAnalysis.h"
#include "ConcurrencyModel.h"
#include "Utils.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <chrono>
#include <sstream>
#include <iomanip>

namespace deadlock {

DeadlockAnalysis::DeadlockAnalysis(llvm::Module &M) : Mod(M) {}

DeadlockAnalysisResult DeadlockAnalysis::run() {
  auto StartTime = std::chrono::high_resolution_clock::now();
  DeadlockAnalysisResult Result;

  using hrc = std::chrono::high_resolution_clock;
  auto T0 = hrc::now();

  llvm::outs() << "=== Deadlock Detection Analysis (Peahen-style) ===\n";
  llvm::outs() << "Module: " << Mod.getName() << "\n\n";

  // Stage 0: Thread analysis
  llvm::outs() << "[1/4] Analyzing threads...\n";
  ThreadAnalysis TA(Mod);
  TA.setVerbose(Verbose);
  TA.run();
  auto ThreadGraph = TA.getThreadGraph();
  Result.NumThreadsDiscovered = ThreadGraph.size();

  // Build thread ID mapping (function -> thread ID)
  std::map<const llvm::Function *, unsigned> ThreadMapping;
  unsigned TID = 1;
  for (const auto &T : TA.getThreadEntryPoints()) {
    if (T.EntryPoint) {
      ThreadMapping[T.EntryPoint] = TID++;
    }
  }
  // Main thread = 0 (default)
  if (auto *MainFn = Mod.getFunction("main")) {
    ThreadMapping[MainFn] = 0;
  }

  auto T1 = hrc::now();
  double ThreadMs = std::chrono::duration<double, std::milli>(T1-T0).count();
  llvm::outs() << "  Discovered " << Result.NumThreadsDiscovered
               << " threads (" << ThreadMs << " ms)\n";
  llvm::outs() << "  Thread mapping: " << ThreadMapping.size() << " functions\n";

  // Stage 1: Context-insensitive lock graph construction
  llvm::outs() << "[2/4] Analyzing locksets (context-insensitive LG)...\n";
  LocksetAnalysis LA(Mod);
  LA.setThreadMapping(ThreadMapping);
  LA.setVerbose(Verbose);
  LA.run();

  const auto &LG = LA.getLockGraph();
  auto T2 = hrc::now();
  double LAMs = std::chrono::duration<double, std::milli>(T2-T1).count();
  llvm::outs() << "  Lock graph: V=" << LG.numVertices()
               << " E=" << LG.numEdges()
               << " (" << LAMs << " ms)\n";

  if (Verbose) {
    llvm::outs() << "  " << LG.toString() << "\n";
  }

  // Stage 2: Deadlock cycle detection with Peahen-style lazy refinements
  llvm::outs() << "[3/4] Detecting deadlocks (with lazy refinements)...\n";
  DeadlockDetector Detector(LA.getLockGraph(), LA, TA);
  if (DetectMustOnly) Detector.setDetectMustOnly(true);
  Detector.setVerbose(Verbose);
  Detector.setMaxCycleLength(MaxCycleLength);

  Result.Deadlocks = Detector.detect();
  Result.NumFunctionsAnalyzed = LA.getSummaries().size();

  auto T3 = hrc::now();
  double DetMs = std::chrono::duration<double, std::milli>(T3-T2).count();

  // Stage 3: Report refinement statistics (always printed, not only verbose
  // so that benchmark harness can parse them).
  llvm::outs() << "[4/4] Refinement statistics (" << DetMs << " ms):\n";
  llvm::outs() << "  Initial cycles:     " << Detector.getInitialCycleCount() << "\n";
  llvm::outs() << "  After thread refine:" << Detector.getAfterThreadRefineCount() << "\n";
  llvm::outs() << "  After gate-lock:    " << Detector.getAfterGateLockCount() << "\n";
  llvm::outs() << "  After path-feasible:" << Detector.getAfterPathFeasibleCount() << "\n";

  auto EndTime = hrc::now();
  Result.AnalysisTimeMs =
      std::chrono::duration<double, std::milli>(EndTime - StartTime).count();

  return Result;
}

std::string DeadlockAnalysisResult::toString() const {
  std::ostringstream OS;

  OS << "=== Deadlock Detection Results ===\n\n";
  OS << "Analysis Time: " << std::fixed << std::setprecision(2)
     << AnalysisTimeMs << " ms\n";
  OS << "Functions Analyzed: " << NumFunctionsAnalyzed << "\n";
  OS << "Threads Discovered: " << NumThreadsDiscovered << "\n";
  OS << "Deadlocks Found: " << Deadlocks.size() << "\n\n";

  if (Deadlocks.empty()) {
    OS << "No deadlocks detected.\n";
  } else {
    OS << "Deadlock Details:\n";
    OS << "-----------------\n";
    for (size_t i = 0; i < Deadlocks.size(); ++i) {
      OS << "\nDeadlock #" << (i + 1) << ":\n";
      OS << Deadlocks[i].toString() << "\n";
    }
  }

  return OS.str();
}

std::string DeadlockAnalysisResult::toJson() const {
  std::ostringstream OS;

  OS << "{\n";
  OS << "  \"analysis_time_ms\": " << std::fixed << std::setprecision(2)
     << AnalysisTimeMs << ",\n";
  OS << "  \"functions_analyzed\": " << NumFunctionsAnalyzed << ",\n";
  OS << "  \"threads_discovered\": " << NumThreadsDiscovered << ",\n";
  OS << "  \"total_deadlocks\": " << Deadlocks.size() << ",\n";
  OS << "  \"deadlocks\": [\n";

  for (size_t i = 0; i < Deadlocks.size(); ++i) {
    if (i > 0) OS << ",\n";
    OS << "    " << Deadlocks[i].toJson();
  }

  OS << "\n  ]\n";
  OS << "}\n";

  return OS.str();
}

std::string DeadlockCycle::toString() const {
  std::ostringstream OS;

  OS << "  Kind: " << (Kind == DeadlockKind::Must ? "Must" : "May") << "\n";
  OS << "  Deadlock Type: " << deadlockTypeToString(DeadlockPattern) << "\n";
  OS << "  Severity: " << severityToString(SeverityLevel) << "\n";
  OS << "  Cycle Type: " << cycleTypeToString(Type) << "\n";
  OS << "  Description: " << Description << "\n";
  if (!CodeLocation.empty()) {
    OS << "  Code Location: " << CodeLocation << "\n";
  }
  OS << "  " << ThreadInfo << "\n";
  OS << "  Resource Competition:\n";
  OS << "    " << ResourceInfo << "\n";
  OS << "  Cycle:\n";

  for (size_t i = 0; i < Cycle.size(); ++i) {
    const auto &Edge = Cycle[i];
    OS << "    [" << (i + 1) << "] " << Edge.From.getName();
    if (!Edge.Traces.empty()) {
      const auto *I = Edge.Traces.front();
      OS << " (at " << getSourceLocation(I) << ")";
    }
    OS << " -> ";
  }
  if (!Cycle.empty()) {
    OS << Cycle[0].From.getName() << "\n";
  }

  OS << "  Edge Details:\n";
  for (size_t i = 0; i < Cycle.size(); ++i) {
    const auto &Edge = Cycle[i];
    OS << "    Edge " << (i + 1) << ": ";
    OS << Edge.From.getName() << " -> " << Edge.To.getName();
    if (Edge.ThreadID > 0) OS << " (Thread T" << Edge.ThreadID << ")";
    if (!Edge.Traces.empty()) {
      OS << " [ ";
      for (size_t j = 0; j < Edge.Traces.size() && j < 3; ++j) {
        if (j > 0) OS << ", ";
        OS << getSourceLocation(Edge.Traces[j]);
      }
      if (Edge.Traces.size() > 3) OS << ", ...";
      OS << " ]";
    }
    OS << "\n";
  }

  if (!RefineReason.empty()) {
    OS << "  Refinement: " << RefineReason << "\n";
  }

  return OS.str();
}

std::string DeadlockCycle::toJson() const {
  std::ostringstream OS;

  OS << "{\n";
  OS << "      \"kind\": \"" << (Kind == DeadlockKind::Must ? "Must" : "May") << "\",\n";
  OS << "      \"deadlock_type\": \"" << deadlockTypeToString(DeadlockPattern) << "\",\n";
  OS << "      \"severity\": \"" << severityToString(SeverityLevel) << "\",\n";
  OS << "      \"cycle_type\": \"" << cycleTypeToString(Type) << "\",\n";
  OS << "      \"description\": \"" << Description << "\",\n";
  if (!CodeLocation.empty()) {
    OS << "      \"code_location\": \"" << CodeLocation << "\",\n";
  }
  OS << "      \"thread_info\": \"" << ThreadInfo << "\",\n";
  OS << "      \"resource_info\": \"" << ResourceInfo << "\",\n";
  OS << "      \"thread_ids\": [";
  bool FirstT = true;
  for (auto TID : ThreadIDs) {
    if (!FirstT) OS << ", ";
    FirstT = false;
    OS << TID;
  }
  OS << "],\n";
  OS << "      \"cycle\": [\n";

  for (size_t i = 0; i < Cycle.size(); ++i) {
    const auto &Edge = Cycle[i];
    OS << "        {\n";
    OS << "          \"from\": \"" << Edge.From.getName() << "\",\n";
    OS << "          \"to\": \"" << Edge.To.getName() << "\",\n";
    OS << "          \"thread_id\": " << Edge.ThreadID << ",\n";
    if (Edge.ContextFunc) {
      OS << "          \"function\": \"" << Edge.ContextFunc->getName().str() << "\",\n";
    }
    OS << "          \"traces\": [";
    for (size_t j = 0; j < Edge.Traces.size() && j < 3; ++j) {
      if (j > 0) OS << ", ";
      OS << "\"" << getSourceLocation(Edge.Traces[j]) << "\"";
    }
    OS << "]\n";
    OS << "        }";
    if (i < Cycle.size() - 1) OS << ",";
    OS << "\n";
  }

  OS << "      ]\n";
  OS << "    }";

  return OS.str();
}

} // namespace deadlock
