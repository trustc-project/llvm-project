//
// Created by xiaoguo on 11/22/25.
//

#ifndef BRICK_IR_LITERALS_ARRAY_H_
#define BRICK_IR_LITERALS_ARRAY_H_

#include <vector>

#include "brick/ir/literal.h"
#include "brick/ir/types/array_type.h"

namespace brick {

class Array final : public Literal {
 public:
  explicit Array(const std::vector<Constant*>& elements);

  static Array* Get(const std::vector<Constant*>&);
  [[nodiscard]] const ArrayType* GetType() const override {
    return static_cast<const ArrayType*>(Constant::GetType());  // NOLINT
  }
  [[nodiscard]] std::string ToString() const override;

  [[nodiscard]] auto begin() const { return elements_.begin(); }
  [[nodiscard]] auto end() const { return elements_.end(); }

 private:
  std::vector<Constant*> elements_;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_ARRAY_H_
