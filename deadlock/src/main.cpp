#include "DeadlockAnalysis.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Program.h"
#include <string>
#include <cctype>
#include <cstdlib>
#include <unistd.h>
#include <fstream>
#include <sstream>
#include <regex>

static llvm::cl::opt<std::string> InputFilename(
    "input", llvm::cl::desc("Input LLVM IR file or C source file (.c)"),
    llvm::cl::value_desc("filename"), llvm::cl::Required);

static llvm::cl::opt<std::string> OutputFilename(
    "output", llvm::cl::desc("Output report file (default: stdout)"),
    llvm::cl::value_desc("filename"));

static llvm::cl::opt<bool> DetectMustOnly(
    "must-only", llvm::cl::desc("Only detect must deadlocks"),
    llvm::cl::init(false));

static llvm::cl::opt<bool> OutputJson(
    "json", llvm::cl::desc("Output report in JSON format"),
    llvm::cl::init(false));

static llvm::cl::opt<bool> Verbose(
    "verbose", llvm::cl::desc("Enable verbose output"),
    llvm::cl::init(false));

static llvm::cl::opt<unsigned> MaxCycleLength(
    "max-cycle-length", llvm::cl::desc("Maximum deadlock cycle length"),
    llvm::cl::init(10));

static llvm::cl::opt<std::string> ClangPath(
    "clang-path", llvm::cl::desc("Path to clang compiler for C source files"),
    llvm::cl::value_desc("path"));

// Check if a file ends with .c (C source file)
static bool isCSourceFile(const std::string &Filename) {
  return Filename.size() > 2 &&
         Filename.substr(Filename.size() - 2) == ".c";
}

// Find clang on the system. Checks the -clang-path option, then common paths.
static std::string findClang() {
  if (!ClangPath.empty()) return ClangPath;

  // Check common clang paths
  const char *Paths[] = {
    "/usr/bin/clang-14",
    "/usr/bin/clang-15",
    "/usr/bin/clang-13",
    "/usr/bin/clang-12",
    "/usr/bin/clang",
    "/home/vv/Downloads/llvm-project-main/build/bin/clang",
  };

  for (const char *P : Paths) {
    if (llvm::sys::fs::exists(P)) return P;
  }

  return "";
}

// =============================================================================
// === CBMC stub-declaration cleanup ===========================================
// =============================================================================
//
// Benchmarks in benchmarks-dl/ are produced by CBMC's goto-binary exporter.
// For each callback-typed function parameter, the exporter emits a *stub*
// forward declaration of the parameter's function type using a fixed
// placeholder name "cbfun$object" (or "cbfun$object_<...>"). Because C does
// not allow function overloads, when a translation unit registers several
// callbacks with different signatures, the stubs all share the name
// "cbfun$object" and produce "conflicting types" errors at compile time.
//
// The stubs are pure forward declarations: they have no body and are never
// called. Removing them is therefore semantically safe and does not affect
// the analysis of the user's code. This helper rewrites the source by
// deleting every line that *declares* (but does not *define*) such a stub.
// We detect such lines by matching the regex
//     ^\s*(<rettype>\s+)+cbfun\$object\s*\([^)]*\)\s*;
// and replacing them with an empty line (preserving line numbering so that
// debug-info line numbers in the compiled IR still match the original file).
//
// Returns the path to the rewritten temporary .c file, or the original path
// if no rewriting was needed.
// =============================================================================
static std::string preprocessCBMCStubs(const std::string &CFile) {
  std::ifstream In(CFile);
  if (!In.is_open()) return CFile;

  std::string Content((std::istreambuf_iterator<char>(In)),
                       std::istreambuf_iterator<char>());
  In.close();

  // Match forward declarations of cbfun$object (CBMC placeholder) of the form:
  //   <type> cbfun$object ( <args> ) ;
  // These are pure stubs (no body) and conflict with each other across
  // different callbacks. Removing them is safe.
  static const std::regex StubRe(
      R"(^[ \t]*(?:[A-Za-z_][A-Za-z_0-9 \t\*]*[ \t])cbfun\$object[ \t]*\([^)]*\)[ \t]*;[ \t]*$)",
      std::regex::multiline);

  std::string Cleaned = std::regex_replace(Content, StubRe, std::string(""));

  // ==================================================================
  // CBMC benchmarks sometimes redeclare compiler builtin functions
  // (e.g. `signed int __sync_sub_and_fetch();`) with incompatible
  // signatures. Clang rejects these with "cannot redeclare builtin
  // function" errors, preventing the analysis from running. These
  // stub declarations have no body and are never called by user code
  // (the real builtins are emitted inline by the compiler), so
  // removing them is semantically safe. Match lines of the form:
  //   <type> __sync_<name> ( ) ;
  // and also the older `__builtin_<name>` pattern.
  // ==================================================================
  static const std::regex BuiltinStubRe(
      R"(^[ \t]*(?:[A-Za-z_][A-Za-z_0-9 \t\*]*[ \t])(?:__sync_|__builtin_)[A-Za-z_0-9]+[ \t]*\([^)]*\)[ \t]*;[ \t]*$)",
      std::regex::multiline);
  Cleaned = std::regex_replace(Cleaned, BuiltinStubRe, std::string(""));

  if (Cleaned == Content) {
    return CFile;  // Nothing to clean; use original file.
  }

  // Write the cleaned content to a temp file.
  std::string TmpC = "/tmp/deadlock_input_" + std::to_string(getpid()) + ".c";
  std::ofstream Out(TmpC);
  if (!Out.is_open()) return CFile;
  Out << Cleaned;
  Out.close();

  if (Verbose) {
    llvm::outs() << "Preprocessed CBMC stubs: " << TmpC << "\n";
  }
  return TmpC;
}

// Compile a C source file to LLVM IR with debug info.
// Returns the path to the temporary .ll file, or empty string on failure.
static std::string compileCToLLVMIR(const std::string &CFile) {
  std::string Clang = findClang();
  if (Clang.empty()) {
    llvm::errs() << "Error: Cannot find clang compiler. Use -clang-path to specify.\n";
    return "";
  }

  // Preprocess CBMC stub declarations that would otherwise produce
  // "conflicting types" errors. This is a no-op for files that don't contain
  // such stubs.
  std::string ActualInput = preprocessCBMCStubs(CFile);

  // Create a temporary file for the LLVM IR output
  std::string TmpFile = "/tmp/deadlock_input_" +
      std::to_string(getpid()) + ".ll";

  // Build the clang command. All supported clang versions (13..15) know how
  // to emit typed-pointer textual IR, but they need different flags:
  //   * Clang 14 (Ubuntu default build) -> typed pointers are the default,
  //     passing any opaque-pointer-related flag causes an "unknown argument"
  //     error so we must not add anything.
  //   * Clang 15 (patched driver in llvm-project1/build) -> defaults to
  //     opaque pointers. Typed IR is enabled with -Xclang -no-opaque-pointers
  //     (the flag must go through the cc1 dispatch since the driver-level
  //     alias is not available on this build).
  // To avoid probe the version explicitly we simply try command 1 (with the
  // -Xclang flag) first; on any non-zero exit we fall back to the plain
  // command and retry once. This is a one-time start-up cost that is
  // negligible compared to analysis time.
  std::string CmdXclang = Clang +
      " -S -emit-llvm -g -O0 -w -Xclang -no-opaque-pointers \"" +
      ActualInput + "\" -o " + TmpFile;
  std::string CmdPlain  = Clang +
      " -S -emit-llvm -g -O0 -w \"" + ActualInput + "\" -o " + TmpFile;

  if (Verbose) {
    llvm::outs() << "Compiling C source (Xclang attempt): " << CmdXclang << "\n";
  }
  int Ret = std::system(CmdXclang.c_str());
  // Verify the output file actually exists — some clang builds report
  // "unknown argument" for -no-opaque-pointers but still return exit 0,
  // leaving no .ll file behind. In that case fall through to CmdPlain.
  if (Ret != 0 || !llvm::sys::fs::exists(TmpFile)) {
    if (Verbose) {
      llvm::outs() << "Xclang attempt failed (rc=" << Ret
                   << "); retrying with plain command.\n";
    }
    Ret = std::system(CmdPlain.c_str());
  }
  if (Ret != 0 || !llvm::sys::fs::exists(TmpFile)) {
    llvm::errs() << "Error: Failed to compile C source file '" << CFile << "'\n";
    return "";
  }

  return TmpFile;
}

/// Strip debug metadata from an LLVM IR (.ll) text file.
///
/// TC (TC mode) compilation enables -debug-info-kind=limited by default,
/// which can generate DIGlobalVariable nodes without the 'name' field.
/// Some LLVM IR parsers reject such nodes. Since deadlock detection does
/// not rely on debug info, we strip it to make the IR parseable.
///
/// Returns the path to a cleaned temp .ll file, or "" on failure.
static std::string stripDebugInfoFromIR(const std::string &IRFile) {
  std::ifstream In(IRFile);
  if (!In.is_open()) return "";

  std::string Content((std::istreambuf_iterator<char>(In)),
                       std::istreambuf_iterator<char>());
  In.close();

  std::string Result;
  Result.reserve(Content.size());
  std::istringstream Lines(Content);
  std::string Line;

  while (std::getline(Lines, Line)) {
    // Skip debug metadata definitions: !N = !DI...
    // e.g. !8 = distinct !DIGlobalVariable(...)
    if (std::regex_search(Line, std::regex("!D(I|ebug)"))) {
      // Replace the entire metadata node with an empty metadata node
      // so that references (!N) still resolve.
      std::regex DefRe("^(\\s*!\\d+\\s*=\\s*).*");
      if (std::regex_search(Line, DefRe)) {
        std::smatch M;
        if (std::regex_match(Line, M, DefRe)) {
          Result += M[1].str() + "!{}\n";
          continue;
        }
      }
      // If it's a continuation line or doesn't match the pattern, skip it
      continue;
    }

    // Remove !dbg !N references from instructions
    Line = std::regex_replace(Line, std::regex(",?\\s*!dbg\\s*!?\\d+"), "");

    // Remove debug-info-kind from module flags
    if (Line.find("!llvm.module.flags") != std::string::npos) {
      // Keep the line but we'll filter individual !{... !"Debug Info Version"...} entries below
    }

    // Skip individual module flag entries that reference debug info
    if (Line.find("\"Debug Info Version\"") != std::string::npos ||
        Line.find("\"debug-info-kind\"") != std::string::npos ||
        Line.find("\"wchar_size\"") != std::string::npos) {
      // Replace with empty metadata to preserve numbering
      std::regex FlagRe("^(\\s*)!\\d+\\s*=\\s*\\{.*\\}");
      if (std::regex_search(Line, FlagRe)) {
        Result += "!{}\n";
        continue;
      }
    }

    Result += Line + "\n";
  }

  // Write to temp file
  std::string TmpFile = IRFile + ".stripped.ll";
  std::ofstream Out(TmpFile);
  if (!Out.is_open()) return "";
  Out << Result;
  Out.close();

  return TmpFile;
}

int main(int argc, char **argv) {
  llvm::InitLLVM X(argc, argv);

  llvm::cl::ParseCommandLineOptions(argc, argv,
                                    "TrustC Deadlock Detection Tool\n");

  // Allow verbose via environment variable (for Clang wrapper integration
  // where command-line flags cannot be passed through the driver).
  if (!Verbose && std::getenv("TRUSTC_VERBOSE")) {
    Verbose = true;
  }

  // Debug: print to stdout (stderr may be swallowed by clang driver)
  llvm::outs() << "[trustc-debug] argc=" << argc
               << " Verbose=" << (Verbose ? 1 : 0)
               << " TRUSTC_VERBOSE=" << (std::getenv("TRUSTC_VERBOSE") ? "set" : "null")
               << " InputFilename=" << InputFilename << "\n";

  std::string IRFile = InputFilename;

  // If the input is a C source file, compile it to LLVM IR first
  if (isCSourceFile(InputFilename)) {
    if (Verbose) {
      llvm::outs() << "Input is C source file, compiling to LLVM IR...\n";
    }
    IRFile = compileCToLLVMIR(InputFilename);
    if (IRFile.empty()) {
      return 1;
    }
    if (Verbose) {
      llvm::outs() << "Compiled to: " << IRFile << "\n";
    }
  }

  // =================================================================
  // IR compatibility: driver-provided opaque-pointer bypass.
  //
  // The patched clang-15 driver hands this tool a temporary .ll file
  // produced with opaque-pointer syntax (``ptr`` keyword throughout).
  // Because this subproject links against LLVM 14 (which still relies
  // on PointerType::getPointerElementType() in internal helpers) the
  // driver-provided IR is not directly consumable.
  //
  // To work around this WITHOUT modifying any driver code we rely on
  // the co-operating test harness to export the environment variable
  //   TRUSTC_DEADLOCK_SRC_C=/abs/path/to/precleaned.c
  // set to the CBMC-precleaned source from which the driver emitted
  // the opaque IR. When we see this variable we bypass the driver's
  // IR entirely and re-emit our own typed-pointer .ll by calling
  // compileCToLLVMIR() (which prefers clang-14 and explicitly passes
  // -no-opaque-pointers). This is a pure tool-side change: the
  // command-line contract
  //   <patched-clang> -fverify=deadlock -c your_code.c -o /dev/null
  // remains 100% unchanged.
  // =================================================================
  if (const char *EnvSrc = std::getenv("TRUSTC_DEADLOCK_SRC_C")) {
    std::string Src = std::string(EnvSrc);
    if (!Src.empty() && llvm::sys::fs::exists(Src)) {
      if (Verbose) {
        llvm::outs() << "[compat] bypass driver IR; re-emitting typed IR from: "
                     << Src << "\n";
      }
      std::string Regenerated = compileCToLLVMIR(Src);
      if (!Regenerated.empty()) {
        IRFile = Regenerated;
      }
    }
  }

  llvm::LLVMContext Context;
  llvm::SMDiagnostic Err;

  // Fallback recovery: the driver-provided / filename-recovered paths
  // above still failed. As a last-ditch effort try to deduce the
  // precleaned .c file by stripping a "-<6hex>.ll" suffix from the
  // .ll path we were given. This only works for certain filename
  // shapes; when it doesn't the diagnostic below fires.
  std::unique_ptr<llvm::Module> ModulePtr = llvm::parseIRFile(IRFile, Err, Context);

  // If parsing failed, try stripping debug metadata (TC compilation
  // generates DIGlobalVariable without 'name' field, which the IR parser
  // may reject). Deadlock detection does not need debug info.
  if (!ModulePtr) {
    if (Verbose) {
      llvm::outs() << "[compat] parseIRFile failed; trying debug-info strip...\n";
    }
    std::string StrippedFile = stripDebugInfoFromIR(IRFile);
    if (!StrippedFile.empty()) {
      Err = llvm::SMDiagnostic();
      ModulePtr = llvm::parseIRFile(StrippedFile, Err, Context);
      if (ModulePtr) {
        if (Verbose) {
          llvm::outs() << "[compat] debug-info strip succeeded.\n";
        }
        IRFile = StrippedFile;
      }
    }
  }

  if (!ModulePtr) {
    const std::string &F = IRFile;
    std::string RecoveredC;
    auto DotLL = F.rfind(".ll");
    if (DotLL != std::string::npos) {
      std::ptrdiff_t Pos = static_cast<std::ptrdiff_t>(DotLL) - 1;
      int HashLen = 0;
      while (Pos >= 0 && HashLen < 6 &&
             (std::isalnum(static_cast<unsigned char>(F[Pos])) || F[Pos] == '_')) {
        ++HashLen;
        --Pos;
      }
      if (HashLen == 6 && Pos >= 0 && F[Pos] == '-') {
        // RecoveredC guess could include ".c" suffix? Not guaranteed, but
        // try to also probe "<guess>.c" when the raw guess doesn't exist.
        RecoveredC = F.substr(0, Pos);
        if (!llvm::sys::fs::exists(RecoveredC)) {
          std::string WithC = RecoveredC + ".c";
          if (llvm::sys::fs::exists(WithC)) RecoveredC = WithC;
        }
      }
    }
    if (!RecoveredC.empty() && llvm::sys::fs::exists(RecoveredC)) {
      if (Verbose) {
        llvm::outs() << "[compat] guess-recompile: " << RecoveredC << "\n";
      }
      Err = llvm::SMDiagnostic();
      std::string Regenerated = compileCToLLVMIR(RecoveredC);
      if (!Regenerated.empty()) {
        IRFile = Regenerated;
        ModulePtr = llvm::parseIRFile(IRFile, Err, Context);
      }
    }
  }

  if (!ModulePtr) {
    llvm::errs() << "Error: Failed to parse input file '"
                 << IRFile << "'\n";
    Err.print(argv[0], llvm::errs());
    return 1;
  }

  llvm::outs() << "Analyzing module: " << InputFilename << "\n";

  deadlock::DeadlockAnalysis DA(*ModulePtr);
  DA.setDetectMustOnly(DetectMustOnly);
  DA.setVerbose(Verbose);
  DA.setMaxCycleLength(MaxCycleLength);

  auto Result = DA.run();

  if (!OutputFilename.empty()) {
    std::error_code EC;
    llvm::raw_fd_ostream OS(OutputFilename, EC);
    if (EC) {
      llvm::errs() << "Error: Cannot open output file '"
                   << OutputFilename << "': " << EC.message() << "\n";
      return 1;
    }
    if (OutputJson) {
      OS << Result.toJson();
    } else {
      OS << Result.toString();
    }
    OS.flush();
    llvm::outs() << "Report written to: " << OutputFilename << "\n";
  } else {
    if (OutputJson) {
      llvm::outs() << Result.toJson();
    } else {
      llvm::outs() << Result.toString();
    }
  }

  if (Result.hasDeadlocks()) {
    llvm::outs() << "\nWARNING: " << Result.Deadlocks.size()
                 << " deadlock(s) detected!\n";
    return 0;
  }

  llvm::outs() << "\nAnalysis complete. No deadlocks found.\n";
  return 0;
}
