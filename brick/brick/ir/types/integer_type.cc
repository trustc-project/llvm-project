//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/types/integer_type.h"

#include "absl/container/node_hash_map.h"
#include "brick/ir/types/opaque_type.h"
#include "fmt/format.h"

namespace brick {

const IntegerType* IntegerType::Get(const unsigned bit_width) {
  static absl::node_hash_map<unsigned, const IntegerType> integer_types;

  return &integer_types.try_emplace(bit_width, bit_width).first->second;
}

[[nodiscard]] bool IntegerType::Equals(const Type& other) const {
  if (this == &other || &other == OpaqueType::Get()) return true;
  const auto other_int = dynamic_cast<const IntegerType*>(&other);
  return other_int ? Equals(*other_int) : false;
}

[[nodiscard]] bool IntegerType::Equals(const IntegerType& other) const {
  return this == &other || bit_width_ == other.bit_width_;
}

[[nodiscard]] std::string IntegerType::ToString() const {
  return fmt::format("i{}", bit_width_);
}

}  // namespace brick