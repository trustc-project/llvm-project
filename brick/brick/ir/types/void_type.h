//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_TYPES_VOID_TYPE_H_
#define BRICK_IR_TYPES_VOID_TYPE_H_

#include "brick/ir/type.h"
#include "brick/ir/types/opaque_type.h"

namespace brick {

class VoidType final : public Type {
 public:
  [[nodiscard]] static const VoidType* Get();

  [[nodiscard]] std::string ToString() const override { return "void"; }

  [[nodiscard]] bool Equals(const Type& other) const override {
    return this == &other || &other == OpaqueType::Get();
  }
  [[nodiscard]] Kind GetKind() const override { return Kind::kVoid; }
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_VOID_TYPE_H_
