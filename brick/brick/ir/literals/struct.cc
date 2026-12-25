//
// Created by xiao on 4/15/26.
//

#include "brick/ir/literals/struct.h"

#include <memory>
#include <ranges>

#include "absl/strings/str_join.h"
#include "brick/ir/types/struct_type.h"
#include "brick/ir/types/void_type.h"
#include "fmt/format.h"

namespace brick {

Struct::Struct(const std::vector<Constant*>& members)
    : Literal(VoidType::Get()), members_(members) {
  std::vector<const Type*> member_types;
  for (const auto member : members_) {
    assert(member);
    member_types.emplace_back(member->GetType());
  }
  SetType(StructType::Get(member_types));
}

Struct* Struct::Get(const std::vector<Constant*>& members) {
  using namespace std;
  static vector<unique_ptr<Struct>> structs;
  auto struct_value = new Struct(members);
  structs.emplace_back(struct_value);
  return struct_value;
}

std::string Struct::ToString() const {
  return fmt::format(
      "{{{}}}",
      absl::StrJoin(members_ | std::views::transform([](const Constant* c) {
                      return c->ToString();
                    }),
                    ", "));
}

}  // namespace brick