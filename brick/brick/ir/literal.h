//
// Created by Xiao Guo on 2026/9/30.
//

#ifndef BRICK_IR_LITERAL_H_
#define BRICK_IR_LITERAL_H_

#include "brick/ir/constant.h"

namespace brick {

class Literal : public Constant {
 protected:
  explicit Literal(const Type* type) : Constant(type) {}
};

}  // namespace brick

#endif  // BRICK_IR_LITERAL_H_
