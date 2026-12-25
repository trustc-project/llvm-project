//
// Created by xiaog on 11/5/25.
//

#ifndef BRICK_IR_LITERALS_FLOATING_POINT_H_
#define BRICK_IR_LITERALS_FLOATING_POINT_H_

#include "brick/ir/literal.h"
#include "brick/ir/types/floating_point_types.h"

namespace brick {

class Float final : public Literal {
 public:
  explicit Float(const float value)
      : Literal(FloatType::Get()), value_(value) {}
  [[nodiscard]] static Float* Get(float);

  [[nodiscard]] std::string ToString() const override {
    return std::to_string(value_);
  }

  [[nodiscard]] float GetValue() const { return value_; }

 private:
  float value_;
};

class Double final : public Literal {
 public:
  explicit Double(const double value)
      : Literal(DoubleType::Get()), value_(value) {}
  [[nodiscard]] static Double* Get(double);

  [[nodiscard]] std::string ToString() const override {
    return std::to_string(value_);
  }

  [[nodiscard]] double GetValue() const { return value_; }

 private:
  double value_;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_FLOATING_POINT_H_
