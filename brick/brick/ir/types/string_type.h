//
// Created by xiao on 4/20/26.
//

#ifndef BRICK_IR_TYPES_STRING_TYPE_H_
#define BRICK_IR_TYPES_STRING_TYPE_H_

#include "brick/ir/type.h"
#include "brick/ir/types/opaque_type.h"

namespace brick {

class StringType : public Type {
 public:
  [[nodiscard]] static const StringType* Get();

  [[nodiscard]] std::string ToString() const override { return "str"; }

  [[nodiscard]] bool Equals(const Type& other) const override {
    return this == &other || &other == OpaqueType::Get();
  }
  [[nodiscard]] Kind GetKind() const override { return Kind::kString; }
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_STRING_TYPE_H_
