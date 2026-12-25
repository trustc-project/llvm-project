//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_EXPRS_INSERT_VALUE_EXPR_H_
#define BRICK_IR_EXPRS_INSERT_VALUE_EXPR_H_

#include "brick/ir/expr.h"
#include "brick/ir/types/void_type.h"

namespace brick {

class InsertValueExpr final : public Expr {
 public:
  explicit InsertValueExpr(Value* inserted_value, Value* aggregate_opd,
                           const std::vector<size_t>& indices,
                           BasicBlock* parent = nullptr)
      : Expr(VoidType::Get(), {inserted_value, aggregate_opd}, parent),
        indices_(indices) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kInsertValue; }

  // [[nodiscard]] auto& GetIndices() const { return indices_; }
  [[nodiscard]] auto Indices() const { return indices_ | std::views::all; }

  [[nodiscard]] const Value* GetAggregateOperand() const {
    return GetOperand(1).value();
  }
  [[nodiscard]] Value* GetAggregateOperand() { return GetOperand(1).value(); }

  [[nodiscard]] Value* GetInsertedValue() { return GetOperand(0).value(); }
  [[nodiscard]] const Value* GetInsertedValue() const {
    return GetOperand(0).value();
  }

  [[nodiscard]] InsertValueExpr* Clone() override {
    return new InsertValueExpr(*this);
  }

  void Accept(IrVisitor& visitor) const override;

 private:
  std::vector<size_t> indices_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_INSERT_VALUE_EXPR_H_
