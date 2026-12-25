//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/types/pointer_type.h"

#include "absl/container/node_hash_map.h"

namespace brick {

const PointerType* PointerType::Get(const Type* pointee_type) {
  static absl::node_hash_map<const Type*, const PointerType> pointer_types;

  return &pointer_types.try_emplace(pointee_type, pointee_type).first->second;
}

[[nodiscard]] bool PointerType::Equals(const Type& other) const {
  if (this == &other || &other == OpaqueType::Get()) return true;
  const auto other_ptr = dynamic_cast<const PointerType*>(&other);
  return other_ptr ? Equals(*other_ptr) : false;
}

[[nodiscard]] bool PointerType::Equals(const PointerType& other) const {
  return this == &other || pointee_type_->Equals(*other.pointee_type_);
}

}  // namespace brick