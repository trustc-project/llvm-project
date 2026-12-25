//
// Created by Xiao Guo on 2026/10/3.
//

#ifndef BRICK_IR_EXPRS_READ_CACHE_EXPR_H_
#define BRICK_IR_EXPRS_READ_CACHE_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/types/opaque_type.h"

namespace brick {

class BasicBlock;
class ReadCacheExpr : public Expr {
 public:
  explicit ReadCacheExpr(const Type* type, BasicBlock* parent = nullptr)
      : Expr(type, {}, parent) {}
  [[nodiscard]] Kind GetKind() const override { return Kind::kReadCache; }
  void Accept(IrVisitor& visitor) const override;
  [[nodiscard]] ReadCacheExpr* Clone() override {
    return new ReadCacheExpr(*this);
  }
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_READ_CACHE_EXPR_H_
