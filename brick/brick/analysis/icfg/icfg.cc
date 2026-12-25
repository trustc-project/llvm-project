//
// Created by xiaoguo on 11/21/25.
//

#include "brick/analysis/icfg/icfg.h"

#include "brick/ir/basic_block.h"

namespace brick {

ICFG::~ICFG() {
  for (auto const bb : basic_blocks_) {
    delete bb;
  }
}

}  // namespace brick