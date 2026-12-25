#ifndef BRICK_IR_EXPRS_GET_ELEM_PTR_EXPR_H_
#define BRICK_IR_EXPRS_GET_ELEM_PTR_EXPR_H_

#include <ranges>

#include "brick/ir/expr.h"
#include "brick/ir/types/pointer_type.h"

namespace brick {

class GetElemPtrExpr final : public Expr {
 public:
  explicit GetElemPtrExpr(Value* ptr, const Type* elem_type,
                          const std::vector<Value*>& indices,
                          BasicBlock* parent = nullptr)
      : Expr(
            PointerType::Get(),
            [&] {
              std::vector operands = {ptr};
              operands.insert(operands.end(), indices.begin(), indices.end());
              return operands;
            }(),
            parent),
        elem_type_(elem_type) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kGetElemPtr; }

  [[nodiscard]] const Value* GetPointer() const {
    return GetOperand(0).value();
  }
  [[nodiscard]] Value* GetPointer() { return GetOperand(0).value(); }

  [[nodiscard]] auto GetElemType() const { return elem_type_; }

  [[nodiscard]] size_t GetNumOfIndices() const {
    return GetNumOfOperands() - 1;
  }
  [[nodiscard]] const Value* GetIndex(const size_t i) const {
    return GetOperand(i + 1).value();
  }
  [[nodiscard]] Value* GetIndex(const size_t i) {
    return GetOperand(i + 1).value();
  }

  [[nodiscard]] auto Indices() const {
    return Operands() | std::views::drop(1);
  }

  [[nodiscard]] GetElemPtrExpr* Clone() override {
    return new GetElemPtrExpr(*this);
  }

  void Accept(IrVisitor& visitor) const override;

 private:
  const Type* elem_type_;
};

}  // namespace brick

#endif
