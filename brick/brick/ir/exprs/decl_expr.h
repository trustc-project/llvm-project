//
// Created by xiaog on 10/31/25.
//

#ifndef BRICK_IR_EXPRS_DECL_EXPR_H_
#define BRICK_IR_EXPRS_DECL_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

class DeclExpr final : public Expr {
 public:
  explicit DeclExpr(const Type *type, BasicBlock *parent = nullptr)
      : Expr(type, {}, parent) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kDecl; }

  [[nodiscard]] DeclExpr *Clone() override { return new DeclExpr(*this); }

  void Accept(IrVisitor &visitor) const override;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_DECL_EXPR_H_
