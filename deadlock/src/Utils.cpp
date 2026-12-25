#include "Utils.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/Casting.h"
#include <sstream>

namespace deadlock {

std::string valueToString(const llvm::Value *V) {
  if (!V) return "null";

  std::string Str;
  llvm::raw_string_ostream OS(Str);

  if (const auto *GV = llvm::dyn_cast<llvm::GlobalValue>(V)) {
    OS << GV->getName();
  } else if (const auto *CI = llvm::dyn_cast<llvm::ConstantInt>(V)) {
    OS << CI->getValue();
  } else if (V->hasName()) {
    OS << V->getName();
  } else {
    OS << "%" << V;
  }

  return OS.str();
}

std::string getSourceLocation(const llvm::Value *V) {
  std::string Str;
  llvm::raw_string_ostream OS(Str);

  if (const auto *I = llvm::dyn_cast<llvm::Instruction>(V)) {
    if (I->hasMetadata("dbg")) {
      const auto &DL = I->getDebugLoc();
      if (DL) {
        OS << DL->getFilename() << ":" << DL->getLine();
        return OS.str();
      }
    }
    OS << I->getParent()->getParent()->getName().str()
       << ":" << I->getParent()->getName().str();
  } else if (const auto *F = llvm::dyn_cast<llvm::Function>(V)) {
    OS << F->getName();
  }

  return OS.str();
}

std::string getFunctionName(const llvm::Function *F) {
  if (!F) return "<null>";
  return F->getName().str();
}

} // namespace deadlock
