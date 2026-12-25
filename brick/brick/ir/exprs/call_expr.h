//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_EXPRS_CALL_EXPR_H_
#define BRICK_IR_EXPRS_CALL_EXPR_H_

#include "brick/ir/expr.h"

namespace brick {

class Function;

class CallExpr final : public Expr {
 public:
  explicit CallExpr(Function *callee, const std::vector<Value *> & = {},
                    BasicBlock * = nullptr);

  [[nodiscard]] Kind GetKind() const override { return Kind::kCall; }

  [[nodiscard]] std::optional<const Function *> GetCaller() const;
  [[nodiscard]] const Function *GetCallee() const { return callee_; }

  [[nodiscard]] std::optional<Function *> GetCaller();
  [[nodiscard]] Function *GetCallee() { return callee_; }

  [[nodiscard]] CallExpr *Clone() override { return new CallExpr(*this); }

  [[nodiscard]] auto Args() const { return Operands(); }
  [[nodiscard]] auto Args() { return Operands(); }
  [[nodiscard]] std::optional<const Value *> GetArg(const size_t i) const {
    return GetOperand(i);
  }
  [[nodiscard]] std::optional<Value *> GetArg(const size_t i) {
    return GetOperand(i);
  }
  void Accept(IrVisitor &visitor) const override;
  void ReplaceAllUses(const absl::flat_hash_map<Value *, Value *> &) override;

 private:
  Function *callee_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPRS_CALL_EXPR_H_
