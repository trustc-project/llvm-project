//
// Created by xiao on 4/15/26.
//

#include "brick/ir/literals/undef.h"

#include <string>

#include "absl/container/node_hash_map.h"
#include "brick/ir/type.h"
#include "fmt/format.h"

namespace brick {

Undef* Undef::Get(const Type* type) {
  using namespace std;
  static absl::node_hash_map<const Type*, Undef> undef_values;
  return &undef_values.try_emplace(type, type).first->second;
}

std::string Undef::ToString() const {
  return fmt::format("{} undef", GetType()->ToString());
}

}  // namespace brick