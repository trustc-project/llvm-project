//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_LITERALS_UNDEF_H_
#define BRICK_IR_LITERALS_UNDEF_H_

#include "brick/ir/literal.h"

namespace brick {

class Undef final : public Literal {
 public:
  explicit Undef(const Type* type) : Literal(type) {}
  [[nodiscard]] static Undef* Get(const Type* type);
  [[nodiscard]] std::string ToString() const override;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_UNDEF_H_
