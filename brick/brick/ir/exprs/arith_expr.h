//
// Created by xiaog on 10/31/25.
//

#ifndef BRICK_IR_EXPRS_ARITH_EXPR_H_
#define BRICK_IR_EXPRS_ARITH_EXPR_H_

#include "brick/ir/exprs/binary_expr.h"

namespace brick {

class ArithExpr final : public BinaryExpr {
 public:
  enum Opcode {
    // Arithmetic Operators
    kAdd,
    kSub,
    kMul,
    kSDiv,
    kUDiv,
    kSRem,
    kURem,
    kFAdd,
    kFSub,
    kFMul,
    kFDiv,
    kFRem,
    // Bitwise Operators
    kShl,
    kLShr,
    kAShr,
    kAnd,
    kOr,
    kXor,
  };

  ArithExpr(Value *lhs, Value *rhs, const Opcode opcode,
            BasicBlock *parent = nullptr)
      : BinaryExpr(lhs->GetType(), lhs, rhs, parent), opcode_(opcode) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kArith; }
  [[nodiscard]] Opcode GetOpcode() const { return opcode_; }
  [[nodiscard]] ArithExpr *Clone() override { return new ArithExpr(*this); }

  void Accept(IrVisitor &visitor) const override;

 private:
  Opcode opcode_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_ARITH_EXPR_H_
