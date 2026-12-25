//
// Created by xiao on 5/6/26.
//

#ifndef BRICK_IR_TYPES_OPAQUE_TYPE_H_
#define BRICK_IR_TYPES_OPAQUE_TYPE_H_

#include "brick/ir/type.h"

namespace brick {

class OpaqueType final : public Type {
 public:
  [[nodiscard]] static const OpaqueType* Get();

  [[nodiscard]] std::string ToString() const override { return "opaque-type"; }

  [[nodiscard]] bool Equals(const Type& other) const override { return true; }

  [[nodiscard]] Kind GetKind() const override { return Kind::kOpaque; }
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_OPAQUE_TYPE_H_
