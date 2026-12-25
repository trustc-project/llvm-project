//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_EXPRS_BINARY_EXPR_H_
#define BRICK_IR_EXPRS_BINARY_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/type.h"

namespace brick {

class BinaryExpr : public Expr {
 public:
  [[nodiscard]] const Value* GetLhs() const { return GetOperand(0).value(); }
  [[nodiscard]] const Value* GetRhs() const { return GetOperand(1).value(); }

  [[nodiscard]] Value* GetLhs() { return GetOperand(0).value(); }
  [[nodiscard]] Value* GetRhs() { return GetOperand(1).value(); }

 protected:
  BinaryExpr(const Type* type, Value* lhs, Value* rhs, BasicBlock* parent)
      : Expr(type, {lhs, rhs}, parent) {
    assert(lhs->GetType()->Equals(*rhs->GetType()));
  }
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_BINARY_EXPR_H_
