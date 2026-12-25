//
// Created by sunht on 12/18/25.
//

#ifndef BRICK_IR_TYPES_ARRAY_TYPE_H_
#define BRICK_IR_TYPES_ARRAY_TYPE_H_

#include "brick/ir/type.h"

namespace brick {

class ArrayType final : public Type {
 public:
  explicit ArrayType(const Type* elem_type, const size_t num_elements)
      : elem_type_(elem_type), num_elements_(num_elements) {}
  [[nodiscard]] static const ArrayType* Get(const Type* elem_type,
                                            size_t num_elements);

  [[nodiscard]] auto GetNumOfElements() const { return num_elements_; }
  [[nodiscard]] const Type* GetElemType() const { return elem_type_; }

  [[nodiscard]] std::string ToString() const override;

  [[nodiscard]] bool Equals(const Type& other) const override;
  [[nodiscard]] bool Equals(const ArrayType& other) const;

  [[nodiscard]] Kind GetKind() const override { return Kind::kArray; }

  [[nodiscard]] std::pair<const Type*, size_t> Flatten() const;

 private:
  const Type* elem_type_;
  size_t num_elements_;
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_ARRAY_TYPE_H_
