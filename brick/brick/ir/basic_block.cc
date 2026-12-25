//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/basic_block.h"

#include "brick/ir/expr.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

const BasicBlockType* BasicBlockType::Get() {
  static const BasicBlockType kBasicBlockType;
  return &kBasicBlockType;
}

BasicBlock::~BasicBlock() {
  for (auto const expr : exprs_) delete expr;
}

void BasicBlock::Append(Expr* const expr) {
  if (nullptr == expr) return;
  exprs_.emplace_back(expr);
  expr->SetParent(this);
}

void BasicBlock::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }

}  // namespace brick