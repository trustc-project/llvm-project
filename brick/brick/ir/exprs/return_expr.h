//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_EXPRS_RETURN_EXPR_H_
#define BRICK_IR_EXPRS_RETURN_EXPR_H_

#include <optional>

#include "brick/ir/expr.h"
#include "brick/ir/types/void_type.h"

namespace brick {

class ReturnExpr final : public Expr {
 public:
  explicit ReturnExpr(Value *value = nullptr, BasicBlock *parent = nullptr)
      : Expr(value ? value->GetType() : VoidType::Get(), {value}, parent) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kReturn; }

  [[nodiscard]] std::optional<const Value *> GetReturnValue() const {
    auto const ret_val = GetOperand(0).value();
    return ret_val ? std::optional(ret_val) : std::nullopt;
  }
  [[nodiscard]] std::optional<Value *> GetReturnValue() {
    auto const ret_val = GetOperand(0).value();
    return ret_val ? std::optional(ret_val) : std::nullopt;
  }
  [[nodiscard]] ReturnExpr *Clone() override { return new ReturnExpr(*this); }
  void Accept(IrVisitor &visitor) const override;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_RETURN_EXPR_H_
