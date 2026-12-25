//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_GLOBAL_VARIABLE_H_
#define BRICK_IR_GLOBAL_VARIABLE_H_

#include <cassert>
#include <optional>

#include "brick/ir/constant.h"
#include "brick/ir/types/pointer_type.h"

namespace brick {

class GlobalVariable : public Constant {
 public:
  explicit GlobalVariable(std::string name, const Type *val_type,
                          const Constant *initializer = nullptr)
      : Constant(PointerType::Get(val_type)),
        name_(std::move(name)),
        initializer_(initializer) {
    assert(initializer == nullptr || val_type->Equals(*initializer->GetType()));
  }

  [[nodiscard]] std::string ToString() const override;
  [[nodiscard]] std::string_view GetName() const { return name_; }
  [[nodiscard]] const PointerType *GetType() const override {
    return static_cast<const PointerType *>(Constant::GetType());  // NOLINT
  }
  [[nodiscard]] const Type *GetValueType() const {
    return GetType()->GetPointeeType();
  }
  [[nodiscard]] std::optional<const Constant *> GetInitializer() const {
    return initializer_ != nullptr ? std::optional(initializer_) : std::nullopt;
  }
  void SetInitializer(const Constant *initializer) {
    initializer_ = initializer;
  }

 private:
  std::string name_;
  const Constant *initializer_;
};

}  // namespace brick

#endif  // BRICK_IR_GLOBAL_VARIABLE_H_
