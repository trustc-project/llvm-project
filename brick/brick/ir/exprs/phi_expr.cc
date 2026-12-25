//
// Created by xiaoguo on 11/20/25.
//

#include "brick/ir/exprs/phi_expr.h"

#include "brick/ir/basic_block.h"
#include "brick/ir/ir_visitor.h"
#include "brick/ir/type.h"

namespace brick {

std::optional<const Value *> PhiExpr::GetIncomingValue(
    const BasicBlock *bb) const {
  auto const it = incoming_values_.find(bb);
  return it == incoming_values_.end() ? std::nullopt
                                      : std::optional(it->second);
}

std::optional<Value *> PhiExpr::GetIncomingValue(BasicBlock *bb) {
  auto const it = incoming_values_.find(bb);
  return it == incoming_values_.end() ? std::nullopt
                                      : std::optional(it->second);
}

bool PhiExpr::AddIncomingValue(BasicBlock *bb, Value *value) {
  assert(bb && value);
  assert(value->GetType()->Equals(*GetType()));
  return incoming_values_.try_emplace(bb, value).second;
}

void PhiExpr::ReplaceAllUses(const absl::flat_hash_map<Value *, Value *> &m) {
  absl::flat_hash_map<BasicBlock *, Value *> new_incoming_values;
  for (auto [bb, val] : incoming_values_) {
    auto new_bb = bb;
    if (const auto it = m.find(bb); it != m.end()) {
      assert(nullptr != dynamic_cast<BasicBlock *>(it->second));
      new_bb = static_cast<BasicBlock *>(it->second);  // NOLINT
    }
    auto new_val = val;
    if (const auto it = m.find(val); it != m.end()) {
      new_val = it->second;  // NOLINT
      assert(new_val->GetType()->Equals(*GetType()));
    }
    new_incoming_values.emplace(new_bb, new_val);
  }
  incoming_values_ = new_incoming_values;
}

void PhiExpr::Accept(IrVisitor &visitor) const { visitor.Visit(*this); }

}  // namespace brick
