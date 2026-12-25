//
// Created by xiao on 4/20/26.
//

#include "brick/ir/literals/null_pointer.h"

namespace brick {

NullPointer* NullPointer::Get() {
  static NullPointer kNullPointer;
  return &kNullPointer;
}

}  // namespace brick