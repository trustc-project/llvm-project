//
// Created by xiao on 3/12/26.
//

#ifndef BRICK_SMT_SOLVER_FACTORY_H_
#define BRICK_SMT_SOLVER_FACTORY_H_
#include <memory>

#include "brick/smt/solver.h"

namespace brick {

enum class SolverKind {
  kZ3,
};

class SolverFactory {
 public:
  static std::unique_ptr<Solver> Create(SolverKind);
};

}  // namespace brick

#endif  // BRICK_SMT_SOLVER_FACTORY_H_
