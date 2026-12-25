//
// Created by Xiao Guo on 2026/10/21.
//

#ifndef BRICK_ANALYSIS_LOOP_LOOP_INFO_H_
#define BRICK_ANALYSIS_LOOP_LOOP_INFO_H_

#include "absl/container/flat_hash_set.h"

namespace brick {

class BasicBlock;

struct Loop {
  const BasicBlock* header;
  absl::flat_hash_set<const BasicBlock*> latches;
};

class LoopInfo {
 public:
  LoopInfo() = default;
  explicit LoopInfo(const absl::flat_hash_set<const Loop*>& loops)
      : loops_(loops) {}
  ~LoopInfo();
  [[nodiscard]] auto GetLoops() const { return loops_; }
  // [[nodiscard]] auto GetTopLevelLoops() const { return top_level_loops_; }

 private:
  absl::flat_hash_set<const Loop*> loops_;
  // absl::flat_hash_set<const Loop*> top_level_loops_;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_LOOP_LOOP_INFO_H_
