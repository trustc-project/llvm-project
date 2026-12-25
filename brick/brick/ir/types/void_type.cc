//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/types/void_type.h"

namespace brick {

const VoidType* VoidType::Get() {
  static const VoidType kVoidType;
  return &kVoidType;
}

}  // namespace brick