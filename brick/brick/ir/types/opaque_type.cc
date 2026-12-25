//
// Created by xiao on 5/6/26.
//

#include "brick/ir/types/opaque_type.h"

namespace brick {

const OpaqueType* OpaqueType::Get() {
  static const OpaqueType kOpaqueType;
  return &kOpaqueType;
}

}  // namespace brick