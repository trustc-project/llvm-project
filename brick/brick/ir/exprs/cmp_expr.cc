//
// Created by xiaog on 10/31/25.
//

#include "brick/ir/exprs/cmp_expr.h"

#include "brick/ir/ir_visitor.h"

namespace brick {

CmpExpr::Predicate CmpExpr::InvertPredicate(Predicate const predicate) {
  static const absl::flat_hash_map<Predicate, Predicate> kInvPredMap = {
      {kICmpEq, kICmpNe},
      {kICmpNe, kICmpEq},
      {kICmpUGt, kICmpULe},
      {kICmpULe, kICmpUGt},
      {kICmpUGe, kICmpULt},
      {kICmpULt, kICmpUGe},
      {kICmpSLt, kICmpSGe},
      {kICmpSGe, kICmpSLt},
      {kICmpSLe, kICmpSGt},
      {kICmpSGt, kICmpSLe},
      // Ordered comparisons
      {kFCmpOEq, kFCmpONe},
      {kFCmpONe, kFCmpOEq},
      {kFCmpOGt, kFCmpOLe},
      {kFCmpOLe, kFCmpOGt},
      {kFCmpOGe, kFCmpOLt},
      {kFCmpOLt, kFCmpOGe},
      // Unordered comparisons
      {kFCmpUEq, kFCmpUNe},
      {kFCmpUNe, kFCmpUEq},
      {kFCmpUGt, kFCmpULe},
      {kFCmpULe, kFCmpUGt},
      {kFCmpUGe, kFCmpULt},
      {kFCmpULt, kFCmpUGe}};
  return kInvPredMap.at(predicate);
}

void CmpExpr::Accept(IrVisitor &visitor) const { visitor.Visit(*this); }

}  // namespace brick