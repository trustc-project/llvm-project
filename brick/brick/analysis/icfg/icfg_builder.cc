//
// Created by xiaoguo on 11/21/25.
//

#include "brick/analysis/icfg/icfg_builder.h"

#include <deque>

#include "absl/strings/str_split.h"
#include "brick/ir/exprs.h"
#include "brick/ir/function.h"
#include "brick/ir/program.h"
#include "icfg_printer.h"

namespace brick {

IcfgBuilder::IcfgBuilder(const AnalysisOptions& opts) : AbstractAnalysis(opts) {
  using namespace std;
  using namespace absl;
  blackbox_fns_ = [](const vector<string_view>& fn_names) {
    return flat_hash_set<string>(fn_names.begin(), fn_names.end());
  }(StrSplit(opts.Get<string>("blackbox").value_or(""), ',', SkipEmpty()));
}

const std::string& IcfgBuilder::Identifier() {
  static const std::string kIdentifier("icfg");
  return kIdentifier;
}

const absl::flat_hash_set<std::string>& IcfgBuilder::AvailableOpts() {
  static const absl::flat_hash_set<std::string> kAvailableOpts = {"blackbox"};
  return kAvailableOpts;
}

void IcfgBuilder::Run(Program& program) {
  using namespace std;
  using namespace absl;

  program_ = &program;

  auto const entry_fn =
      program.GetFunction(GetOptions().Get("entry").value_or("main"))
          .value_or(nullptr);
  assert(entry_fn);

  flat_hash_set<const GlobalVariable*> globals_ref;
  for (auto gv : program.Globals()) {
    globals_ref.emplace(gv);
  }
  icfg_ = make_unique<ICFG>(globals_ref);
  bb_map_.clear();
  local_var_map_.clear();

  flat_hash_map<CallExpr*, pair<BasicBlock*, BasicBlock*>> call_sites;

  deque worklist = {entry_fn};
  unordered_set<const Function*> visited;
  while (!worklist.empty()) {
    auto fn = worklist.front();
    worklist.pop_front();
    if (visited.emplace(fn).second) {
      for (auto [call, site] : UnwrapFunction(fn)) {
        worklist.emplace_back(call->GetCallee());
        call_sites.emplace(call, site);
      }
    }
  }

  for (auto const [call, site] : call_sites) {
    auto const callee = call->GetCallee();
    size_t args_cnt = 0;
    for (auto const arg : call->Args()) {
      auto const phi = dynamic_cast<PhiExpr*>(
          local_var_map_.at(callee->GetParameter(args_cnt++).value()));
      phi->AddIncomingValue(site.first, local_var_map_.contains(arg)
                                            ? local_var_map_.at(arg)
                                            : arg);
    }
    icfg_->AddCallEdge(site.first,
                       bb_map_.at(callee->GetEntry().value()).front());

    // This collects the source of return values for our individual calls.
    // Sometimes there is an exit block in the target function, and in that case
    // the phi expression contains only one term
    for (const auto ret : callee->Collect<ReturnExpr>()) {
      const auto pred = bb_map_.at(ret->GetParent().value()).back();
      icfg_->AddReturnEdge(pred, site.second, site.first);
    }
  }

  if (entry_fn->GetNumOfParams()) {
    auto const entry = new BasicBlock();

    for (const auto param : entry_fn->Parameters()) {
      auto const copy = param->Clone();
      const auto phi = dynamic_cast<PhiExpr*>(local_var_map_.at(param));
      phi->AddIncomingValue(entry, copy);
      entry->Append(copy);
    }
    icfg_->AddBasicBlock(entry);
    icfg_->AddNormalEdge(entry,
                         bb_map_.at(entry_fn->GetEntry().value()).front());
    icfg_->SetEntry(entry);
  } else {
    icfg_->SetEntry(bb_map_.at(entry_fn->GetEntry().value()).front());
  }
}

absl::flat_hash_map<CallExpr*, std::pair<BasicBlock*, BasicBlock*>>
IcfgBuilder::UnwrapFunction(Function* fn) {
  using namespace std;
  using namespace absl;

  flat_hash_map<CallExpr*, pair<BasicBlock*, BasicBlock*>> call_sites;
  flat_hash_map<PhiExpr*, PhiExpr*> phi_map;
  vector<Expr*> expr_copies;

  // assert(fn->GetEntry().has_value());
  deque worklist = {fn->GetEntry().value()};
  flat_hash_set<BasicBlock*> visited;

  // 准备第一个 BasicBlock
  auto bb_copy = new BasicBlock();
  for (auto param : fn->Parameters()) {
    auto const phi = new PhiExpr(param->GetType());
    local_var_map_.emplace(param, phi);
    icfg_->SetSrc(phi, param);
    bb_copy->Append(phi);
  }

  while (!worklist.empty()) {
    auto bb = worklist.front();
    worklist.pop_front();
    if (visited.emplace(bb).second) {
      for (auto const expr : bb->Exprs()) {
        Expr* expr_copy = nullptr;
        if (auto const call = dynamic_cast<CallExpr*>(expr)) {
          if (const auto callee = call->GetCallee();
              callee->IsDeclaration() ||
              blackbox_fns_.contains(callee->GetName())) {
            expr_copy = call->Clone();
          } else {
            pair<BasicBlock*, BasicBlock*> site;

            icfg_->AddBasicBlock(bb_copy);
            bb_map_[bb].emplace_back(bb_copy);
            site.first = bb_copy;

            bb_copy = new BasicBlock();
            site.second = bb_copy;

            call_sites.emplace(call, site);

            if (call->GetType()->GetKind() != Type::Kind::kVoid)
              expr_copy = new ReadCacheExpr(call->GetType());
          }
        } else if (auto phi = dynamic_cast<PhiExpr*>(expr)) {
          auto phi_copy = new PhiExpr(phi->GetType());
          phi_map.emplace(phi, phi_copy);
          expr_copy = phi_copy;
        } else if (auto ret = dynamic_cast<ReturnExpr*>(expr)) {
          Value* ret_val = ret->GetReturnValue().value_or(nullptr);
          expr_copy = ret_val ? new CacheExpr(ret_val) : nullptr;
        } else {
          expr_copy = expr->Clone();
        }
        // A call to a defined function returning void has no expression to
        // place in the copied block; skip the null placeholder entirely.
        if (expr_copy) {
          bb_copy->Append(expr_copy);
          local_var_map_.emplace(expr, expr_copy);
          icfg_->SetSrc(expr_copy, expr);
          expr_copies.emplace_back(expr_copy);
        }
      }

      icfg_->AddBasicBlock(bb_copy);
      bb_map_[bb].emplace_back(bb_copy);

      for (auto successor : fn->Successors(bb)) {
        worklist.emplace_back(successor);
      }

      bb_copy = new BasicBlock();
    }
  }
  delete bb_copy;

  for (auto [phi, copy] : phi_map) {
    for (auto [bb, value] : phi->IncomingValues()) {
      copy->AddIncomingValue(bb_map_[bb].back(), local_var_map_.contains(value)
                                                     ? local_var_map_.at(value)
                                                     : value);
    }
  }

  for (auto const copy : expr_copies) {
    if (nullptr == dynamic_cast<PhiExpr*>(copy))
      copy->ReplaceAllUses(local_var_map_);
  }

  // With the condition on the edge, we may not need those comparison
  // expression in the basic block
  for (auto [edge, cond] : fn->Edges()) {
    for (auto& cmp : cond) {
      cmp.ReplaceAllUses(local_var_map_);
    }
    icfg_->AddNormalEdge(bb_map_.at(edge.source).back(),
                         bb_map_.at(edge.target).front(), cond);
  }

  return call_sites;
}

void IcfgBuilder::PrintResult(std::ostream& os) const {
  if (icfg_) {
    IcfgPrinter::Print(*icfg_, os);
  } else {
    os << "null";
  }
}

}  // namespace brick
