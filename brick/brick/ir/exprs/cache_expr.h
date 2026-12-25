//
// Created by Xiao Guo on 2026/10/3.
//

#ifndef BRICK_IR_EXPRS_CACHE_EXPR_H_
#define BRICK_IR_EXPRS_CACHE_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/types/void_type.h"

namespace brick {

class CacheExpr : public Expr {
 public:
  explicit CacheExpr(Value* val, BasicBlock* parent = nullptr)
      : Expr(VoidType::Get(), {val}, parent) {}
  [[nodiscard]] Value* GetCachedValue() { return GetOperand(0).value(); }
  [[nodiscard]] const Value* GetCachedValue() const {
    return GetOperand(0).value();
  }
  [[nodiscard]] Kind GetKind() const override { return Kind::kCache; }
  void Accept(IrVisitor& visitor) const override;
  [[nodiscard]] CacheExpr* Clone() override { return new CacheExpr(*this); }
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_CACHE_EXPR_H_
