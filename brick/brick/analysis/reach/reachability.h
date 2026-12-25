//
// Created by xiao on 12/17/25.
//

#ifndef BRICK_ANALYSIS_REACH_REACHABILITY_H_
#define BRICK_ANALYSIS_REACH_REACHABILITY_H_

#include "absl/container/flat_hash_map.h"

namespace brick {

class Literal;
class Expr;

struct ReachableTarget {
  std::string name;
  const Expr* expr;
  absl::flat_hash_map<const Expr*, std::vector<const Literal*>> valuation;
};

typedef std::vector<ReachableTarget> Reachability;

}  // namespace brick

#endif  // BRICK_ANALYSIS_REACH_REACHABILITY_H_
