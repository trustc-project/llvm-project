//
// Created by xiaoguo on 10/27/25.
//
#include "brick/frontend/llvm/utils.h"

#include <cassert>
#include <deque>

#include "llvm/Analysis/CFG.h"
#include "llvm/IR/Function.h"

namespace brick {

std::pair<absl::flat_hash_map<const llvm::BasicBlock *,
                              absl::flat_hash_set<const llvm::BasicBlock *>>,
          absl::flat_hash_map<const llvm::BasicBlock *,
                              absl::flat_hash_set<const llvm::BasicBlock *>>>
CollectEdges(const llvm::Function &fn) {
  using namespace llvm;
  using namespace std;
  absl::flat_hash_map<const BasicBlock *,
                      absl::flat_hash_set<const BasicBlock *>>
      in_edges, out_edges;

  deque worklist = {&fn.getEntryBlock()};
  absl::flat_hash_set<const BasicBlock *> visited;
  while (!worklist.empty()) {
    auto curr = worklist.front();
    worklist.pop_front();
    if (visited.emplace(curr).second) {
      const auto terminator = curr->getTerminator();
      assert(terminator);
      for (int idx = 0; idx < terminator->getNumSuccessors(); idx++) {
        auto successor = terminator->getSuccessor(idx);
        in_edges[successor].emplace(curr);
        out_edges[curr].emplace(successor);
        worklist.emplace_back(successor);
      }
    }
  }
  return {in_edges, out_edges};
}

std::vector<const llvm::BasicBlock *> TopologicalSort(
    const llvm::Function &fn) {
  using namespace std;
  using namespace llvm;

  vector<const BasicBlock *> sorted_basic_blocks;

  auto [in_edges, out_edges] = CollectEdges(fn);

  SmallVector<pair<const BasicBlock *, const BasicBlock *>, 5> back_edges;
  FindFunctionBackedges(fn, back_edges);
  for (auto &[src, dest] : back_edges) {
    in_edges[dest].erase(src);
    out_edges[src].erase(dest);
  }

  deque worklist = {&fn.getEntryBlock()};
  while (!worklist.empty()) {
    auto curr = worklist.front();
    worklist.pop_front();
    sorted_basic_blocks.push_back(curr);
    for (auto successor : out_edges[curr]) {
      in_edges[successor].erase(curr);
      if (in_edges[successor].empty()) {
        worklist.emplace_back(successor);
      }
    }
  }

  return sorted_basic_blocks;
}

}  // namespace brick
