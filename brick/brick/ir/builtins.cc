//
// Created by xiao on 5/6/26.
//

#include "brick/ir/builtins.h"

#include "brick/ir/exprs/decl_expr.h"
#include "brick/ir/function.h"
#include "brick/ir/types.h"

namespace brick {

absl::flat_hash_map<std::string_view, std::function<Function*()>>
    Builtins::name_to_creator_ = {
        {"__assert__", CreateAssert},
        {"__abs__", CreateAbs},
        {"__abort__", CreateAbort},
        {"__nondet_int__", CreateNondetInt},
        {"__nondet_float__", CreateNondetFloat},
        {"__nondet_double__", CreateNondetDouble},
};

std::optional<Function*> Builtins::Create(const std::string_view name) {
  const auto it = name_to_creator_.find(name);
  return it != name_to_creator_.end() ? std::optional(it->second())
                                      : std::nullopt;
}
Function* Builtins::CreateAssert() {
  return new Function(VoidType::Get(), "__assert__",
                      {new DeclExpr(IntegerType::Get(1))});
}
Function* Builtins::CreateAbs() {
  return new Function(OpaqueType::Get(), "__abs__",
                      {new DeclExpr(OpaqueType::Get())});
}

Function* Builtins::CreateAbort() {
  return new Function(VoidType::Get(), "__abort__", {});
}

Function* Builtins::CreateNondetInt() {
  return new Function(IntegerType::Get(32), "__nondet_int__", {});
}

Function* Builtins::CreateNondetDouble() {
  return new Function(DoubleType::Get(), "__nondet_double__", {});
}
Function* Builtins::CreateNondetFloat() {
  return new Function(FloatType::Get(), "__nondet_float__", {});
}

}  // namespace brick