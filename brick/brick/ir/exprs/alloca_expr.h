//
// Created by sunht on 12/18/25.
//

#ifndef BRICK_IR_EXPRS_ALLOCA_EXPR_H_
#define BRICK_IR_EXPRS_ALLOCA_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/types/pointer_type.h"

namespace brick {

// Alloca means "allocate memory that is automatically freed"
class AllocaExpr final : public Expr {
 public:
  explicit AllocaExpr(const Type *allocated_type, Value *size,
                      BasicBlock *parent = nullptr)
      : Expr(PointerType::Get(), {size}, parent),
        allocated_type_(allocated_type) {
    assert(allocated_type_);
    assert(size);
  }

  [[nodiscard]] Kind GetKind() const override { return Kind::kAlloca; }

  [[nodiscard]] const Type *GetAllocatedType() const { return allocated_type_; }
  [[nodiscard]] const Value *GetSize() const { return *GetOperand(0); }
  [[nodiscard]] AllocaExpr *Clone() override { return new AllocaExpr(*this); }
  void Accept(IrVisitor &visitor) const override;

 private:
  const Type *allocated_type_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_ALLOCA_EXPR_H_