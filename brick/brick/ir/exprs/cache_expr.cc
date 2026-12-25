//
// Created by Xiao Guo on 2026/10/3.
//

#include "brick/ir/exprs/cache_expr.h"

#include <brick/ir/ir_visitor.h>

namespace brick {

void CacheExpr::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }

}  // namespace brick