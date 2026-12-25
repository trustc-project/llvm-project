//
// Created by xiao on 3/9/26.
//

#ifndef BRICK_SMT_SOLVER_H_
#define BRICK_SMT_SOLVER_H_

#include "absl/container/flat_hash_map.h"
#include "brick/ir/literal.h"

namespace brick {

class BasicBlock;
class PhiExpr;
class Expr;
class CmpExpr;

class Solver {
 public:
  enum Result { kSat, kUnsat, kUnknown };
  virtual ~Solver() = default;

  virtual void EncodeNonPhi(const Expr*) = 0;
  virtual void EncodePhi(const PhiExpr*, const BasicBlock*) = 0;

  virtual void AddVariable(const Expr*) = 0;
  virtual void AddConstr(const CmpExpr& cmp) = 0;
  virtual Result Check() = 0;
  [[nodiscard]] virtual absl::flat_hash_map<const Expr*,
                                            std::vector<const Literal*>>
  GetSol() const = 0;
  virtual void Push() = 0;
  virtual void Advance(unsigned) = 0;
  virtual void Rewind(unsigned) = 0;
  virtual void Pop() = 0;
};

}  // namespace brick

#endif  // BRICK_SMT_SOLVER_H_
