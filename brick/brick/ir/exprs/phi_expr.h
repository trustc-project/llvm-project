//
// Created by xiaog on 10/31/25.
//

#ifndef BRICK_IR_EXPRS_PHI_EXPR_H_
#define BRICK_IR_EXPRS_PHI_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

class BasicBlock;

class PhiExpr final : public Expr {
 public:
  explicit PhiExpr(const Type *type, BasicBlock *parent = nullptr)
      : Expr(type, {}, parent) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kPhi; }

  bool AddIncomingValue(BasicBlock *bb, Value *value);

  [[nodiscard]] PhiExpr *Clone() override { return new PhiExpr(*this); }
  void ReplaceAllUses(const absl::flat_hash_map<Value *, Value *> &) override;

  [[nodiscard]] auto IncomingValues() {
    return incoming_values_ | std::views::all;
  }
  [[nodiscard]] auto IncomingValues() const {
    return incoming_values_ |
           std::views::transform(
               [](const auto &incoming)
                   -> std::pair<const BasicBlock *, const Value *> {
                 return incoming;
               });
  }

  std::optional<const Value *> GetIncomingValue(const BasicBlock *) const;
  std::optional<Value *> GetIncomingValue(BasicBlock *);
  void Accept(IrVisitor &visitor) const override;

  void Clear() { incoming_values_.clear(); }

 private:
  absl::flat_hash_map<BasicBlock *, Value *> incoming_values_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_PHI_EXPR_H_
