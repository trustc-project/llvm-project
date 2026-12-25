//
// Created by Xiao Guo on 2026/9/28.
//

#include "brick/ir/exprs/alloca_expr.h"

#include "brick/ir/ir_visitor.h"
namespace brick {

void AllocaExpr::Accept(IrVisitor &visitor) const { visitor.Visit(*this); }

}  // namespace brick
