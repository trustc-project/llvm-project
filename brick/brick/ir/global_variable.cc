//
// Created by xiao on 4/15/26.
//

#include "brick/ir/global_variable.h"

#include "fmt/format.h"

namespace brick {

std::string GlobalVariable::ToString() const {
  std::string str = fmt::format("{} {}", GetValueType()->ToString(), GetName());
  if (initializer_ != nullptr)
    str += fmt::format(" = {}", initializer_->ToString());
  return str;
}

}  // namespace brick