//
// Created by xiaog on 10/31/25.
//

#ifndef BRICK_IR_EXPRS_CMP_EXPR_H_
#define BRICK_IR_EXPRS_CMP_EXPR_H_

#include "brick/ir/exprs/binary_expr.h"
#include "brick/ir/types/integer_type.h"

namespace brick {

class CmpExpr final : public BinaryExpr {
 public:
  // Relational and Equality Operators
  enum Predicate {
    kICmpEq,
    kICmpNe,

    // Signed comparisons
    kICmpSGt,
    kICmpSGe,
    kICmpSLt,
    kICmpSLe,

    // Unsigned comparisons
    kICmpUGt,
    kICmpUGe,
    kICmpULt,
    kICmpULe,

    // Floating-point comparisons
    kFCmpFalse,
    kFCmpTrue,
    kFCmpOrd,  // Ordered (neither operand is NaN)
    kFCmpUno,  // Unordered (either operand is NaN)

    // Ordered comparisons
    kFCmpOEq,
    kFCmpONe,
    kFCmpOGt,
    kFCmpOGe,
    kFCmpOLt,
    kFCmpOLe,

    // Unordered comparisons
    kFCmpUEq,
    kFCmpUNe,
    kFCmpUGt,
    kFCmpUGe,
    kFCmpULt,
    kFCmpULe,

  };
  [[nodiscard]] Kind GetKind() const override { return Kind::kCmp; }

  [[nodiscard]] static Predicate InvertPredicate(Predicate);

  CmpExpr(Value *lhs, Value *rhs, const Predicate pred,
          BasicBlock *parent = nullptr)
      : BinaryExpr(IntegerType::Get(1), lhs, rhs, parent), predicate_(pred) {}

  [[nodiscard]] Predicate GetPredicate() const { return predicate_; }

  [[nodiscard]] CmpExpr *Clone() override { return new CmpExpr(*this); }

  void Accept(IrVisitor &visitor) const override;

 private:
  Predicate predicate_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_CMP_EXPR_H_
