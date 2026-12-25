//
// Created by sunht on 12/18/25.
//

#include "brick/ir/types/array_type.h"

#include "absl/container/node_hash_map.h"
#include "brick/ir/types/opaque_type.h"
#include "fmt/format.h"

namespace brick {

const ArrayType* ArrayType::Get(const Type* elem_type,
                                const size_t num_elements) {
  static absl::node_hash_map<std::pair<const Type*, const size_t>,
                             const ArrayType>
      array_types;
  return &array_types
              .try_emplace({elem_type, num_elements}, elem_type, num_elements)
              .first->second;
}

bool ArrayType::Equals(const Type& other) const {
  if (this == &other || &other == OpaqueType::Get()) return true;
  const auto other_array = dynamic_cast<const ArrayType*>(&other);
  return other_array ? Equals(*other_array) : false;
}

bool ArrayType::Equals(const ArrayType& other) const {
  if (this == &other) return true;
  return num_elements_ == other.num_elements_ &&
         elem_type_->Equals(*other.elem_type_);
}

std::string ArrayType::ToString() const {
  return fmt::format("[{} x {}]", num_elements_, elem_type_->ToString());
}

std::pair<const Type*, size_t> ArrayType::Flatten() const {
  if (const auto array_type = dynamic_cast<const ArrayType*>(elem_type_)) {
    auto [base_type, size] = array_type->Flatten();
    return {base_type, size * num_elements_};
  }
  return {elem_type_, num_elements_};
}

}  // namespace brick