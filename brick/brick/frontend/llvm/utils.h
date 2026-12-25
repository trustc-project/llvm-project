//
// Created by xiaoguo on 10/27/25.
//

#ifndef BRICK_FRONTEND_LLVM_UTILS_H_
#define BRICK_FRONTEND_LLVM_UTILS_H_

#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "llvm/IR/DebugInfoMetadata.h"

namespace llvm {

class Module;
class Function;
class BasicBlock;

}  // namespace llvm

namespace brick {

std::pair<absl::flat_hash_map<const llvm::BasicBlock*,
                              absl::flat_hash_set<const llvm::BasicBlock*>>,
          absl::flat_hash_map<const llvm::BasicBlock*,
                              absl::flat_hash_set<const llvm::BasicBlock*>>>
CollectEdges(const llvm::Function&);

std::vector<const llvm::BasicBlock*> TopologicalSort(const llvm::Function&);

}  // namespace brick

#endif  // BRICK_FRONTEND_LLVM_UTILS_H_
