//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_VALUE_H_
#define BRICK_IR_VALUE_H_

namespace brick {

class Type;

class Value {
 public:
  [[nodiscard]] virtual const Type* GetType() const { return type_; }
  virtual ~Value() = default;

 protected:
  explicit Value(const Type* type) : type_(type) {}
  void SetType(const Type* type) { type_ = type; }

 private:
  const Type* type_;
};

}  // namespace brick

#endif  // BRICK_IR_VALUE_H_