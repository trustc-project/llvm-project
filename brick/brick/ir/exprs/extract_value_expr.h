//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_EXPRS_EXTRACT_VALUE_EXPR_H_
#define BRICK_IR_EXPRS_EXTRACT_VALUE_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

class ExtractValueExpr final : public Expr {
 public:
  explicit ExtractValueExpr(const Type* type, Value* operand,
                            const std::vector<size_t>& indices,
                            BasicBlock* parent = nullptr)
      : Expr(type, {operand}, parent), indices_(indices) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kExtractValue; }

  // [[nodiscard]] auto& GetIndices() const { return indices_; }
  [[nodiscard]] auto Indices() const { return indices_ | std::views::all; }

  [[nodiscard]] const Value* GetOperand() const {
    return Expr::GetOperand(0).value();
  }
  [[nodiscard]] Value* GetOperand() { return Expr::GetOperand(0).value(); }

  [[nodiscard]] ExtractValueExpr* Clone() override {
    return new ExtractValueExpr(*this);
  }

  void Accept(IrVisitor& visitor) const override;

 private:
  std::vector<size_t> indices_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_EXTRACT_VALUE_EXPR_H_
