//
// Created by Xiao Guo on 2026/10/21.
//

#include "brick/analysis/loop/loop_info_wrapper.h"

#include "brick/ir/basic_block.h"
#include "brick/ir/function.h"
#include "brick/ir/program.h"
#include "brick/utils/graph/dominator_tree.h"
#include "fmt/format.h"

namespace brick {

const std::string& LoopInfoWrapper::Identifier() {
  static const std::string kIdentifier("loop-info");
  return kIdentifier;
}

const absl::flat_hash_set<std::string>& LoopInfoWrapper::AvailableOpts() {
  static const absl::flat_hash_set<std::string> kAvailableOpts = {};
  return kAvailableOpts;
}

void LoopInfoWrapper::PrintResult(std::ostream& os) const {
  if (loop_info_) {
    os << fmt::format("{} loop(s) found", loop_info_->GetLoops().size());
  } else {
    os << "null";
  }
}
void LoopInfoWrapper::Run(Program& program) {
  using namespace std;
  using namespace absl;
  flat_hash_map<const BasicBlock*, Loop*> header_to_loop;
  for (auto const f : program.Functions()) {
    if (f->IsDeclaration()) {
      continue;
    }
    DominatorTree<const BasicBlock*> dom_tree(f->GetAsGraph(),
                                              f->GetEntry().value());
    for (auto const bb : *f) {
      for (auto const succ : f->Successors(bb)) {
        if (!dom_tree.Dominates(succ, bb)) {
          continue;
        }
        auto [it, inserted] = header_to_loop.emplace(succ, nullptr);
        if (inserted) {
          it->second = new Loop{.header = succ, .latches = {}};
        }
        it->second->latches.emplace(bb);
      }
    }
  }
  flat_hash_set<const Loop*> loops;
  for (auto loop : header_to_loop | views::values) {
    loops.insert(loop);
  }
  loop_info_ = make_unique<LoopInfo>(loops);
}

}  // namespace brick