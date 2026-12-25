//
// Created by xiao on 4/20/26.
//

#include "brick/ir/types/string_type.h"

namespace brick {

const StringType* StringType::Get() {
  static const StringType kStringType;
  return &kStringType;
}

}  // namespace brick