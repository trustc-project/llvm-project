//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_TYPES_INTEGER_TYPE_H_
#define BRICK_IR_TYPES_INTEGER_TYPE_H_

#include <cassert>
#include <cstdint>

#include "brick/ir/type.h"

namespace brick {

class IntegerType final : public Type {
 public:
  explicit IntegerType(const unsigned bit_width) : bit_width_(bit_width) {
    assert(bit_width_ <= 64);
  }

  [[nodiscard]] static const IntegerType* Get(unsigned);

  [[nodiscard]] unsigned GetBitWidth() const { return bit_width_; }
  [[nodiscard]] std::string ToString() const override;

  [[nodiscard]] bool Equals(const Type& other) const override;

  [[nodiscard]] bool Equals(const IntegerType& other) const;

  [[nodiscard]] uint64_t GetMask() const {
    return (UINT64_MAX >> (64 - bit_width_));
  }

  [[nodiscard]] Kind GetKind() const override { return Kind::kInteger; }

 private:
  unsigned bit_width_;
};

;

}  // namespace brick

#endif  // BRICK_IR_TYPES_INTEGER_TYPE_H_
