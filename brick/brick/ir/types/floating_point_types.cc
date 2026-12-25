//
// Created by xiaog on 11/5/25.
//

#include "brick/ir/types/floating_point_types.h"

namespace brick {

const FloatType* FloatType::Get() {
  static const FloatType kFloatType;
  return &kFloatType;
}

const DoubleType* DoubleType::Get() {
  static const DoubleType kDoubleType;
  return &kDoubleType;
}

}  // namespace brick