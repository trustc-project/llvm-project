//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_TYPE_H_
#define BRICK_IR_TYPE_H_

#include <string>

namespace brick {

class Type {
 public:
  enum class Kind {
    kVoid,
    kInteger,
    kFloat,
    kDouble,
    kOpaque,
    kPointer,
    kStruct,
    kString,
    kArray,
    kFunction,
    kBasicBlock
  };
  virtual ~Type() = default;
  [[nodiscard]] virtual std::string ToString() const = 0;
  [[nodiscard]] virtual bool Equals(const Type&) const = 0;
  [[nodiscard]] virtual Kind GetKind() const = 0;
};

}  // namespace brick

#endif  // BRICK_IR_TYPE_H_