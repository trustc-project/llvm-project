//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_CONSTANT_H_
#define BRICK_IR_CONSTANT_H_

#include <string>

#include "brick/ir/value.h"

namespace brick {

class Constant : public Value {
 public:
  [[nodiscard]] virtual std::string ToString() const = 0;

 protected:
  explicit Constant(const Type* type) : Value(type) {}
};
}  // namespace brick

#endif  // BRICK_IR_CONSTANT_H_