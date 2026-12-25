//
// Created by xiaoguo on 10/26/25.
//

#include "brick/ir/program.h"

#include <cassert>

#include "brick/ir/function.h"
#include "brick/ir/global_variable.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

Program::Program(const absl::flat_hash_set<GlobalVariable*>& globals,
                 const absl::flat_hash_set<Function*>& functions,
                 Metadata metadata)
    : globals_(globals), functions_(functions), metadata_(std::move(metadata)) {
  for (auto const fn : functions) {
    const bool success = name_to_fn_.try_emplace(fn->GetName(), fn).second;
    assert(success);
  }
  for (auto const gv : globals_) {
    const bool success = name_to_global_.try_emplace(gv->GetName(), gv).second;
    assert(success);
  }
}

Program::~Program() {
  for (auto const fn : functions_) delete fn;
  for (auto const gv : globals_) delete gv;
}

void Program::Accept(IrVisitor& visitor) const { visitor.Visit(*this); }

}  // namespace brick