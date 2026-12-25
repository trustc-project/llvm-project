#ifndef DEADLOCK_UTILS_H
#define DEADLOCK_UTILS_H

#include "llvm/IR/Value.h"
#include "llvm/IR/Function.h"
#include <string>

namespace deadlock {

std::string valueToString(const llvm::Value *V);

std::string getSourceLocation(const llvm::Value *V);

std::string getFunctionName(const llvm::Function *F);

} // namespace deadlock

#endif
