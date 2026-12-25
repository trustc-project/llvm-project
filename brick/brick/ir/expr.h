//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_EXPR_H_
#define BRICK_IR_EXPR_H_

#include <optional>
#include <ranges>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "brick/ir/value.h"

namespace brick {

class BasicBlock;
class IrVisitor;

class Expr : public Value {
 public:
  enum class Kind {
    kDecl,
    kArith,
    kCmp,
    kCast,

    kAlloca,
    kLoad,
    kStore,
    kGetElemPtr,

    kExtractValue,
    kInsertValue,

    kCall,
    kPhi,
    kReturn,
    kSelect,

    kCache,
    kReadCache,

  };
  [[nodiscard]] virtual Kind GetKind() const = 0;

  [[nodiscard]] std::optional<BasicBlock *> GetParent() {
    return parent_ ? std::optional(parent_) : std::nullopt;
  }
  [[nodiscard]] std::optional<const BasicBlock *> GetParent() const {
    return parent_ ? std::optional(parent_) : std::nullopt;
  }
  void SetParent(BasicBlock *parent) { parent_ = parent; }

  [[nodiscard]] virtual Expr *Clone() = 0;
  virtual void Accept(IrVisitor &) const = 0;
  virtual void ReplaceAllUses(const absl::flat_hash_map<Value *, Value *> &);

 protected:
  explicit Expr(const Type *type, const std::vector<Value *> &operands,
                BasicBlock *parent)
      : Value(type), operands_(operands), parent_(parent) {}

  [[nodiscard]] auto Operands() { return operands_ | std::views::all; }
  [[nodiscard]] auto Operands() const {
    return operands_ | std::views::transform([](const Value *v) { return v; });
  }

  [[nodiscard]] std::size_t GetNumOfOperands() const {
    return operands_.size();
  }

  [[nodiscard]] std::optional<const Value *> GetOperand(
      const size_t idx) const {
    return idx < operands_.size() ? std::optional(operands_[idx])
                                  : std::nullopt;
  }

  [[nodiscard]] std::optional<Value *> GetOperand(const size_t idx) {
    return idx < operands_.size() ? std::optional(operands_[idx])
                                  : std::nullopt;
  }

 private:
  std::vector<Value *> operands_;
  BasicBlock *parent_;
};

}  // namespace brick

#endif  // BRICK_IR_EXPR_H_
