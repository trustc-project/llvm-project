//
// Created by xiaoguo on 11/1/25.
//

#include "brick/ir/types/function_type.h"

#include <memory>

#include "absl/strings/str_join.h"
#include "brick/ir/types/opaque_type.h"
#include "fmt/format.h"

namespace brick {

std::string FunctionType::ToString() const {
  return fmt::format(
      "({}) -> {}",
      absl::StrJoin(param_types_ | std::views::transform([](const Type* type) {
                      return type->ToString();
                    }),
                    ", "),
      ret_type_->ToString());
}

const FunctionType* FunctionType::Get(
    const Type* ret_type, const std::vector<const Type*>& param_types) {
  using namespace std;
  static vector<unique_ptr<const FunctionType>> function_types;
  auto fn_type = new const FunctionType(ret_type, param_types);
  function_types.emplace_back(fn_type);
  return fn_type;
}

[[nodiscard]] bool FunctionType::Equals(const Type& other) const {
  if (this == &other || &other == OpaqueType::Get()) return true;
  const auto other_fn = dynamic_cast<const FunctionType*>(&other);
  return other_fn ? Equals(*other_fn) : false;
}

[[nodiscard]] bool FunctionType::Equals(const FunctionType& other) const {
  if (this == &other) return true;
  if (!ret_type_->Equals(*other.ret_type_) ||
      param_types_.size() != other.param_types_.size())
    return false;

  for (size_t i = 0, end = param_types_.size(); i < end; ++i) {
    if (!param_types_[i]->Equals(*other.param_types_[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace brick