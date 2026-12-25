//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_LITERALS_INTEGER_H_
#define BRICK_IR_LITERALS_INTEGER_H_

#include <memory>
#include <string>

#include "brick/ir/literal.h"
#include "brick/ir/types/integer_type.h"

namespace brick {

class Integer final : public Literal {
 public:
  Integer(const IntegerType* type, const uint64_t value)
      : Literal(type), value_(value & type->GetMask()) {}

  [[nodiscard]] static Integer* Get(const IntegerType* type, uint64_t value);

  [[nodiscard]] const IntegerType* GetType() const override {
    return static_cast<const IntegerType*>(Constant::GetType());  // NOLINT
  }
  [[nodiscard]] auto GetBitWidth() const { return GetType()->GetBitWidth(); }
  [[nodiscard]] std::string ToString() const override;

  // 无效bit已被置为0，例如，对于32位整数，返回值的高32位全部为0
  [[nodiscard]] uint64_t GetValue() const { return value_; }

 private:
  const uint64_t value_;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_INTEGER_H_
