//
// Created by Xiao Guo on 2026/9/28.
//

#include "brick/ir/exprs/insert_value_expr.h"

#include "brick/ir/ir_visitor.h"

namespace brick {

void InsertValueExpr::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }
}  // namespace brick