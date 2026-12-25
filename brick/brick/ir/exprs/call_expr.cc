//
// Created by xiaog on 10/28/25.
//

#include "brick/ir/exprs/call_expr.h"

#include "absl/strings/str_join.h"
#include "brick/ir/basic_block.h"
#include "brick/ir/exprs/decl_expr.h"
#include "brick/ir/function.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

CallExpr::CallExpr(Function *callee, const std::vector<Value *> &args,
                   BasicBlock *parent)
    : Expr(callee->GetReturnType(), args, parent), callee_(callee) {
  assert(callee->GetNumOfParams() == args.size());
  for (size_t i = 0, end = args.size(); i < end; i++) {
    assert(callee->GetParameter(i).value()->GetType()->Equals(
        *args[i]->GetType()));
  }
}

std::optional<const Function *> CallExpr::GetCaller() const {
  auto bb = GetParent();
  if (bb.has_value()) {
    return bb.value()->GetParent();
  }
  return std::nullopt;
  // return GetParent().and_then(
  //     [](const BasicBlock *bb) { return bb->GetParent(); });
}

std::optional<Function *> CallExpr::GetCaller() {
  auto bb = GetParent();
  if (bb.has_value()) {
    return bb.value()->GetParent();
  }
  return std::nullopt;
  // return GetParent().and_then([](BasicBlock *bb) { return bb->GetParent();
  // });
}

void CallExpr::ReplaceAllUses(const absl::flat_hash_map<Value *, Value *> &m) {
  Expr::ReplaceAllUses(m);
  if (const auto it = m.find(callee_); it != m.end()) {
    const auto new_callee = dynamic_cast<Function *>(it->second);
    assert(new_callee != nullptr);
    assert(new_callee->GetFunctionType()->Equals(*callee_->GetFunctionType()));
    callee_ = new_callee;
  }
}

void CallExpr::Accept(IrVisitor &visitor) const { visitor.Visit(*this); }
}  // namespace brick