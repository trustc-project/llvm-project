//
// Created by Xiao Guo on 2026/9/28.
//

#include "brick/ir/ir_visitor.h"

#include "brick/ir/basic_block.h"
#include "brick/ir/function.h"
#include "brick/ir/program.h"

namespace brick {

void IrVisitor::Visit(const Program& prog) {
  for (const auto f : prog.Functions()) {
    f->Accept(*this);
  }
}
void IrVisitor::Visit(const Function& f) {
  for (const auto bb : f) {
    bb->Accept(*this);
  }
}

void IrVisitor::Visit(const BasicBlock& bb) {
  for (const auto expr : bb.Exprs()) {
    expr->Accept(*this);
  }
}

}  // namespace brick