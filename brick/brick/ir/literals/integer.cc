//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/literals/integer.h"

#include "absl/container/node_hash_map.h"
#include "fmt/format.h"

namespace brick {

Integer* Integer::Get(const IntegerType* type, const uint64_t value) {
  using namespace std;
  static absl::node_hash_map<pair<const IntegerType*, const uint64_t>, Integer>
      integers;
  Integer integer(type, value);
  return &integers.try_emplace({type, integer.GetValue()}, integer)
              .first->second;
}

std::string Integer::ToString() const {
  return fmt::format("{} {:#x}", GetType()->ToString(), value_);
}

}  // namespace brick