//
// Created by Xiao Guo on 2026/10/3.
//

#include "brick/ir/exprs/read_cache_expr.h"

#include "brick/ir/ir_visitor.h"

namespace brick {

void ReadCacheExpr::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }

}  // namespace brick