//
// Created by Xiao Guo on 2026/10/21.
//

#include "brick/analysis/loop/loop_info.h"

namespace brick {

LoopInfo::~LoopInfo() {
  for (const auto loop : loops_) delete loop;
}

}  // namespace brick