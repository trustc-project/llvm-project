//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/expr.h"

#include "brick/ir/type.h"

namespace brick {

void Expr::ReplaceAllUses(
    const absl::flat_hash_map<Value *, Value *> &operand_map) {
  for (auto &operand : operands_) {
    if (auto it = operand_map.find(operand); it != operand_map.end()) {
      assert(operand->GetType()->Equals(*it->second->GetType()));
      operand = it->second;
    }
  }
}

}  // namespace brick
