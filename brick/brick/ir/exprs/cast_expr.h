#ifndef BRICK_IR_EXPRS_CAST_EXPR_H_
#define BRICK_IR_EXPRS_CAST_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

enum CastKind {
  kTrunc,
  kZExt,
  kSExt,

  kFPToUI,
  kFPToSI,
  kUIToFP,
  kSIToFP,
  kFPTrunc,
  kFPExt,

  kBitCast,

  kPtrToInt,
  kIntToPtr,
};

class CastExpr final : public Expr {
 public:
  CastExpr(const Type *type, Value *src, const CastKind kind,
           BasicBlock *parent = nullptr)
      : Expr(type, {src}, parent), kind_(kind) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kCast; }

  [[nodiscard]] const Value *GetSource() const { return GetOperand(0).value(); }
  [[nodiscard]] Value *GetSource() { return GetOperand(0).value(); }
  [[nodiscard]] CastKind GetCastKind() const { return kind_; }
  [[nodiscard]] const Type *GetSrcType() const {
    return GetSource()->GetType();
  }
  [[nodiscard]] const Type *GetDestType() const { return GetType(); }

  [[nodiscard]] CastExpr *Clone() override { return new CastExpr(*this); }

  void Accept(IrVisitor &visitor) const override;

 private:
  CastKind kind_;
};

}  // namespace brick

#endif
