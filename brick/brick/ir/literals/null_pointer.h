//
// Created by xiao on 4/20/26.
//

#ifndef BRICK_IR_LITERALS_NULL_POINTER_H_
#define BRICK_IR_LITERALS_NULL_POINTER_H_

#include "brick/ir/literal.h"
#include "brick/ir/types/pointer_type.h"

namespace brick {

class NullPointer : public Literal {
 public:
  explicit NullPointer() : Literal(PointerType::Get()) {}
  [[nodiscard]] static NullPointer* Get();
  [[nodiscard]] std::string ToString() const override { return "nullptr"; }
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_NULL_POINTER_H_
