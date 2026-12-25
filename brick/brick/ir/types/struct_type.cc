//
// Created by xiaoguo on 11/21/25.
//

#include "brick/ir/types/struct_type.h"

#include <ranges>

#include "absl/container/node_hash_map.h"
#include "absl/strings/str_join.h"
#include "brick/ir/types/opaque_type.h"
#include "fmt/format.h"

namespace brick {

const StructType* StructType::Get(
    const std::vector<const Type*>& member_types) {
  using namespace std;
  static absl::node_hash_map<string, const StructType> struct_types;
  const StructType struct_type(member_types);
  return &struct_types.try_emplace(struct_type.ToString(), struct_type)
              .first->second;
}

std::string StructType::ToString() const {
  using namespace std;
  return fmt::format(
      "struct {{{}}}",
      absl::StrJoin(member_types_ | views::transform([](const Type* type) {
                      return type->ToString();
                    }),
                    ", "));
}

std::optional<const Type*> StructType::GetMemberType(const size_t i) const {
  return i < member_types_.size() ? std::optional(member_types_[i])
                                  : std::nullopt;
}

[[nodiscard]] bool StructType::Equals(const Type& other) const {
  if (this == &other || &other == OpaqueType::Get()) return true;
  const auto other_struct = dynamic_cast<const StructType*>(&other);
  return other_struct ? Equals(*other_struct) : false;
}

[[nodiscard]] bool StructType::Equals(const StructType& other) const {
  if (this == &other) return true;
  if (member_types_.size() != other.member_types_.size()) {
    return false;
  }
  for (size_t i = 0, end = member_types_.size(); i < end; ++i) {
    if (!member_types_[i]->Equals(*other.member_types_[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace brick