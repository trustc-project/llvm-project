#ifndef BRICK_IR_EXPRS_LOAD_EXPR_H_
#define BRICK_IR_EXPRS_LOAD_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

class LoadExpr final : public Expr {
 public:
  explicit LoadExpr(const Type *type, Value *pointer,
                    BasicBlock *parent = nullptr)
      : Expr(type, {pointer}, parent) {
    assert(pointer);
  }

  [[nodiscard]] Kind GetKind() const override { return Kind::kLoad; }

  [[nodiscard]] const Value *GetPointer() const {
    return GetOperand(0).value();
  }
  [[nodiscard]] Value *GetPointer() { return GetOperand(0).value(); }

  [[nodiscard]] LoadExpr *Clone() override { return new LoadExpr(*this); }
  void Accept(IrVisitor &visitor) const override;
};

}  // namespace brick

#endif