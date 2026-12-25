//
// Created by xiao on 5/6/26.
//

#ifndef BRICK_IR_BUILTINS_H_
#define BRICK_IR_BUILTINS_H_

#include "absl/container/flat_hash_map.h"

namespace brick {

class Function;

// TODO: check this class
class Builtins {
 public:
  static std::optional<Function*> Create(std::string_view);
  static Function* CreateAssert();
  static Function* CreateAbort();
  static Function* CreateNondetInt();
  static Function* CreateNondetDouble();
  static Function* CreateNondetFloat();
  static Function* CreateAbs();

 private:
  static absl::flat_hash_map<std::string_view, std::function<Function*()>>
      name_to_creator_;
};

}  // namespace brick

#endif  // BRICK_IR_BUILTINS_H_
