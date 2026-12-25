//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_EXPRS_SELECT_EXPR_H_
#define BRICK_IR_EXPRS_SELECT_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/type.h"
#include "brick/ir/types/integer_type.h"

namespace brick {

class SelectExpr final : public Expr {
 public:
  explicit SelectExpr(Value* cond, Value* true_value, Value* false_value,
                      BasicBlock* parent = nullptr)
      : Expr(true_value->GetType(), {cond, true_value, false_value}, parent) {
    assert(cond->GetType()->Equals(*IntegerType::Get(1)));
    assert(true_value->GetType()->Equals(*false_value->GetType()));
  }

  [[nodiscard]] Kind GetKind() const override { return Kind::kSelect; }

  [[nodiscard]] const Value* GetCondition() const {
    return GetOperand(0).value();
  }
  [[nodiscard]] const Value* GetTrueValue() const {
    return GetOperand(1).value();
  }
  [[nodiscard]] const Value* GetFalseValue() const {
    return GetOperand(2).value();
  }

  [[nodiscard]] Value* GetCondition() { return GetOperand(0).value(); }
  [[nodiscard]] Value* GetTrueValue() { return GetOperand(1).value(); }
  [[nodiscard]] Value* GetFalseValue() { return GetOperand(2).value(); }

  [[nodiscard]] SelectExpr* Clone() override { return new SelectExpr(*this); }

  void Accept(IrVisitor& visitor) const override;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_SELECT_EXPR_H_
