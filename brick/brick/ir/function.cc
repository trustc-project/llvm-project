//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/function.h"

#include "brick/ir/basic_block.h"
#include "brick/ir/exprs/decl_expr.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

Function::Function(const Type* ret_type, std::string name,
                   const std::vector<DeclExpr*>& parameters)
    : Constant(nullptr), name_(std::move(name)), parameters_(parameters) {
  assert(ret_type != nullptr);
  std::vector<const Type*> param_types;
  param_types.reserve(parameters.size());
  for (auto const param : parameters) {
    param_types.emplace_back(param->GetType());
  }
  SetType(PointerType::Get(FunctionType::Get(ret_type, param_types)));
}

Function::~Function() {
  for (auto const param : parameters_) delete param;
  for (const auto bb : basic_blocks_) delete bb;
}

void Function::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }

}  // namespace brick