//
// Created by xiaoguo on 11/22/25.
//

#include "brick/ir/literals/array.h"

#include <cassert>
#include <memory>
#include <ranges>

#include "absl/strings/str_join.h"
#include "brick/ir/types/array_type.h"
#include "brick/ir/types/void_type.h"
#include "fmt/format.h"

namespace brick {

Array::Array(const std::vector<Constant*>& elements)
    : Literal(ArrayType::Get(elements[0]->GetType(), elements.size())),
      elements_(elements) {
#ifndef NDEBUG
  const auto elem_type = elements.front()->GetType();
  for (size_t i = 1; i < elements_.size(); ++i) {
    assert(elem_type->Equals(*elements_[i]->GetType()));
  }
#endif
}

Array* Array::Get(const std::vector<Constant*>& elements) {
  static std::vector<std::unique_ptr<Array>> arrays;
  auto arr = new Array(elements);
  arrays.emplace_back(arr);
  return arr;
}

std::string Array::ToString() const {
  return fmt::format(
      "{{{}}}",
      absl::StrJoin(elements_ | std::views::transform([](const Constant* c) {
                      return c->ToString();
                    }),
                    ", "));
}

}  // namespace brick