//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_BASIC_BLOCK_H_
#define BRICK_IR_BASIC_BLOCK_H_

#include <list>
#include <optional>
#include <ranges>

#include "brick/ir/type.h"
#include "brick/ir/value.h"

namespace brick {

class Expr;
class Function;
class IrVisitor;

class BasicBlockType final : public Type {
 public:
  [[nodiscard]] static const BasicBlockType* Get();

  [[nodiscard]] std::string ToString() const override { return "basic-block"; }

  [[nodiscard]] bool Equals(const Type& other) const override {
    return this == &other;
  }
  [[nodiscard]] Kind GetKind() const override { return Kind::kBasicBlock; }
};

class BasicBlock final : public Value {
 public:
  explicit BasicBlock(Function* parent = nullptr)
      : Value(BasicBlockType::Get()), parent_(parent) {}
  ~BasicBlock() override;

  void SetParent(Function* parent) { parent_ = parent; }

  [[nodiscard]] std::optional<const Function*> GetParent() const {
    return parent_ ? std::optional(parent_) : std::nullopt;
  }

  [[nodiscard]] std::optional<Function*> GetParent() {
    return parent_ ? std::optional(parent_) : std::nullopt;
  }

  [[nodiscard]] auto Exprs() { return exprs_ | std::views::all; }
  [[nodiscard]] auto Exprs() const {
    return exprs_ |
           std::views::transform([](const Expr* expr) { return expr; });
  }

  [[nodiscard]] auto RevExprs() { return exprs_ | std::views::reverse; }
  [[nodiscard]] auto RevExprs() const {
    return exprs_ | std::views::reverse |
           std::views::transform([](const Expr* expr) { return expr; });
  }

  void Append(Expr*);
  void Accept(IrVisitor&) const;

 private:
  Function* parent_;
  std::list<Expr*> exprs_;
};

}  // namespace brick

#endif  // BRICK_IR_BASIC_BLOCK_H_
