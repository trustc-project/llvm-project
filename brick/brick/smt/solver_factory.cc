//
// Created by xiao on 3/12/26.
//

#include "brick/smt/solver_factory.h"

#include "brick/smt/solvers/z3_solver.h"

namespace brick {

std::unique_ptr<Solver> SolverFactory::Create(SolverKind const kind) {
  using namespace std;
  switch (kind) {
    case SolverKind::kZ3:
      return make_unique<Z3Solver>();
    default:
      assert(0 && "this line shouldn't be reached");
  }
  return nullptr;
}

}  // namespace brick