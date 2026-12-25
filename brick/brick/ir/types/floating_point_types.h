//
// Created by xiaog on 11/5/25.
//

#ifndef BRICK_IR_TYPES_FLOATING_POINT_TYPES_H_
#define BRICK_IR_TYPES_FLOATING_POINT_TYPES_H_

#include "brick/ir/type.h"
#include "brick/ir/types/opaque_type.h"

namespace brick {

class FloatingPointType : public Type {};

class FloatType final : public FloatingPointType {
 public:
  [[nodiscard]] static const FloatType* Get();

  [[nodiscard]] std::string ToString() const override { return "float"; }

  [[nodiscard]] bool Equals(const Type& other) const override {
    return this == &other || &other == OpaqueType::Get();
  }

  [[nodiscard]] Kind GetKind() const override { return Kind::kFloat; };
};

class DoubleType final : public FloatingPointType {
 public:
  [[nodiscard]] static const DoubleType* Get();

  [[nodiscard]] std::string ToString() const override { return "double"; }

  [[nodiscard]] bool Equals(const Type& other) const override {
    return this == &other || &other == OpaqueType::Get();
  }
  [[nodiscard]] Kind GetKind() const override { return Kind::kDouble; }
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_FLOATING_POINT_TYPES_H_
