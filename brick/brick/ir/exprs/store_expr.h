#ifndef BRICK_IR_EXPRS_STORE_EXPR_H_
#define BRICK_IR_EXPRS_STORE_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/types/void_type.h"

namespace brick {

class StoreExpr final : public Expr {
 public:
  explicit StoreExpr(Value* value, Value* ptr, BasicBlock* parent = nullptr)
      : Expr(VoidType::Get(), {value, ptr}, parent) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kStore; }
  [[nodiscard]] const Value* GetValue() const { return GetOperand(0).value(); }
  [[nodiscard]] const Value* GetPointer() const {
    return GetOperand(1).value();
  }

  [[nodiscard]] Value* GetValue() { return GetOperand(0).value(); }
  [[nodiscard]] Value* GetPointer() { return GetOperand(1).value(); }

  [[nodiscard]] StoreExpr* Clone() override { return new StoreExpr(*this); }

  void Accept(IrVisitor& visitor) const override;
};

}  // namespace brick

#endif