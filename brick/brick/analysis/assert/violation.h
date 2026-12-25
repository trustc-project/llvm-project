//
// Created by Xiao Guo on 2026/10/29.
//

#ifndef BRICK_ANALYSIS_ASSERT_VIOLATION_H_
#define BRICK_ANALYSIS_ASSERT_VIOLATION_H_
#include <optional>

#include "absl/container/flat_hash_map.h"

namespace brick {
class Literal;
class CallExpr;
class Expr;

struct Violation {
  std::optional<const CallExpr*> assert;
  absl::flat_hash_map<const Expr*, std::vector<const Literal*>> valuation;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ASSERT_VIOLATION_H_
