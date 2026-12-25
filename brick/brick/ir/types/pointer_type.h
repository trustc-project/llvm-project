//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_TYPES_POINTER_TYPE_H_
#define BRICK_IR_TYPES_POINTER_TYPE_H_

#include "brick/ir/type.h"
#include "brick/ir/types/opaque_type.h"

namespace brick {

class PointerType final : public Type {
 public:
  explicit PointerType(const Type* pointee_type)
      : pointee_type_(pointee_type) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kPointer; };

  [[nodiscard]] static const PointerType* Get(const Type* = OpaqueType::Get());

  [[nodiscard]] std::string ToString() const override {
    return IsOpaque() ? "ptr" : pointee_type_->ToString() + "*";
  }

  [[nodiscard]] auto GetPointeeType() const -> const Type* {
    return pointee_type_;
  }

  [[nodiscard]] bool Equals(const Type& other) const override;

  [[nodiscard]] bool Equals(const PointerType& other) const;

  [[nodiscard]] bool IsOpaque() const {
    return pointee_type_ == OpaqueType::Get();
  }

 private:
  const Type* pointee_type_;
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_POINTER_TYPE_H_
