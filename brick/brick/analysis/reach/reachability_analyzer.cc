//
// Created by xiao on 12/18/25.
//

#include "brick/analysis/reach/reachability_analyzer.h"

#include "absl/log/log.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "brick/analysis/icfg/icfg_builder.h"
#include "brick/analysis/loop/loop_info_wrapper.h"
#include "brick/ir/basic_block.h"
#include "brick/ir/exprs.h"
#include "brick/ir/function.h"
#include "brick/ir/program.h"
#include "brick/smt/solver_factory.h"
#include "fmt/format.h"

namespace brick {

ReachabilityAnalyzer::ReachabilityAnalyzer(const AnalysisOptions& opts)
    : AbstractAnalysis(opts) {}

const std::string& ReachabilityAnalyzer::Identifier() {
  static const std::string kIdentifier("reach");
  return kIdentifier;
}

const absl::flat_hash_set<std::string>& ReachabilityAnalyzer::AvailableOpts() {
  static const absl::flat_hash_set<std::string> kAvailableOpts = {
      "targets", "bound", "loop-bound"};
  return kAvailableOpts;
}

void ReachabilityAnalyzer::Run(Program& program) {
  using namespace std;

  program_ = &program;

  const auto targets = options_.Get("targets").value_or("");

  targets_ = absl::StrSplit(targets, ',', absl::SkipEmpty());
  loop_bound_ = options_.Get<unsigned>("loop-bound");

  reachability_ = make_unique<Reachability>();
  if (targets_.empty()) {
    return;
  }

  solver_ = SolverFactory::Create(SolverKind::kZ3);

  AnalysisOptions icfg_opts;
  icfg_opts.Set("blackbox", targets);
  IcfgBuilder icfg_builder(icfg_opts);
  icfg_builder.Run(program);
  icfg_ = icfg_builder.GetResult().value();

  const AnalysisOptions loop_info_opts;
  LoopInfoWrapper loop_info_wrapper(loop_info_opts);
  loop_info_wrapper.Run(program);

  loop_header_cnt_.clear();
  for (const auto loop : loop_info_wrapper.GetResult().value()->GetLoops()) {
    loop_header_cnt_.emplace(loop->header, 0);
  }

  graph::Traversal traversal(icfg_->GetAsGraph());
  const auto bound = options_.Get<unsigned>("bound").value_or(kDefaultBound_);
  // std::cout << bound << std::endl;
  active_seg_lengths_ = stack<unsigned>();
  active_seg_lengths_.emplace(0);
  traversal.DFS(icfg_->GetEntry().value(), *this, bound);
}

graph::TravAction ReachabilityAnalyzer::Discover(const BasicBlock* const& bb) {
  for (const auto expr : bb->Exprs()) {
    if (const auto call = dynamic_cast<const CallExpr*>(expr)) {
      if (auto callee_name = call->GetCallee()->GetName();
          targets_.contains(callee_name)) {
        ReachableTarget reachable_target;
        reachable_target.name = callee_name;
        reachable_target.expr = icfg_->GetSrcOf(call).value();
        for (auto& [var, values] : solver_->GetSol()) {
          reachable_target.valuation.emplace(icfg_->GetSrcOf(var).value(),
                                             values);
        }
        reachability_->emplace_back(reachable_target);
        return graph::TravAction::kStop;

      } else if (callee_name.starts_with("__nondet_")) {
        solver_->AddVariable(call);
      } else {
        // Other functions should be supported by the embedding solvers
        solver_->EncodeNonPhi(expr);
      }
    } else if (const auto phi = dynamic_cast<const PhiExpr*>(expr)) {
      solver_->EncodePhi(phi, curr_path_.back());
    } else if (const auto decl = dynamic_cast<const DeclExpr*>(expr)) {
      // TODO: 未处理
      if (dynamic_cast<const PointerType*>(decl->GetType())) {
      } else {
        solver_->AddVariable(decl);
      }
    } else {
      solver_->EncodeNonPhi(expr);
    }
  }
  // Don't append 'bb' to the tail of 'curr_path_' at the very beginning
  active_seg_lengths_.top()++;
  curr_path_.emplace_back(bb);
  return graph::TravAction::kContinue;
}

graph::TravAction ReachabilityAnalyzer::Advance(
    const BasicBlock* const& source, const BasicBlock* const& target) {
  const auto header_it = loop_header_cnt_.find(target);
  if (header_it != loop_header_cnt_.end() && loop_bound_.has_value() &&
      header_it->second >= *loop_bound_) {
    return graph::TravAction::kSkip;
  }
  switch (const auto edge = icfg_->GetEdge(source, target).value(); edge.kind) {
    case IcfgEdge::kNormal:
      solver_->Push();
      if (!edge.condition.empty()) {
        for (const auto& cmp : edge.condition) {
          solver_->AddConstr(cmp);
        }
        switch (solver_->Check()) {
          case Solver::kUnsat:
          case Solver::kUnknown:
            solver_->Pop();
            return graph::TravAction::kSkip;
            break;
          default:
            break;
        }
      }
      break;
    case IcfgEdge::kCall:
      active_seg_lengths_.emplace(0);
      call_site_stack_.emplace(source);
      solver_->Push();
      break;
    case IcfgEdge::kReturn:
      if (call_site_stack_.top() != edge.call_site) {
        return graph::TravAction::kSkip;
      }
      solver_->Rewind(active_seg_lengths_.top());
      inactive_seg_lengths_.emplace(active_seg_lengths_.top());
      active_seg_lengths_.pop();
      call_site_stack_.pop();
      solver_->Push();
      break;
  }
  if (header_it != loop_header_cnt_.end()) {
    header_it->second++;
  }
  return graph::TravAction::kContinue;
}

graph::TravAction ReachabilityAnalyzer::Reverse(
    const BasicBlock* const& source, const BasicBlock* const& target) {
  switch (const auto edge = icfg_->GetEdge(source, target).value(); edge.kind) {
    case IcfgEdge::kNormal:
      solver_->Pop();
      break;
    case IcfgEdge::kCall:
      assert(active_seg_lengths_.top() == 0);
      active_seg_lengths_.pop();
      call_site_stack_.pop();
      solver_->Pop();
      break;
    case IcfgEdge::kReturn:
      solver_->Pop();
      active_seg_lengths_.emplace(inactive_seg_lengths_.top());
      inactive_seg_lengths_.pop();
      solver_->Advance(active_seg_lengths_.top());
      call_site_stack_.push(edge.call_site);
      break;
  }

  if (const auto header_it = loop_header_cnt_.find(target);
      header_it != loop_header_cnt_.end()) {
    header_it->second--;
  }

  return graph::TravAction::kContinue;
}

graph::TravAction ReachabilityAnalyzer::Finish(const BasicBlock* const&) {
  curr_path_.pop_back();
  active_seg_lengths_.top()--;
  return graph::TravAction::kContinue;
}

void ReachabilityAnalyzer::PrintResult(std::ostream& os) const {
  if (reachability_) {
    const Metadata& metadata = program_->GetMetadata();
    unsigned indent = 0;
    for (auto& [name, expr, valuation] : *reachability_) {
      os << std::string(indent, ' ')
         << fmt::format(
                "\'{}\' at line {} is reachable. A valuation found by BRICK is "
                "as follows.\n",
                name, metadata.GetLine(expr).value_or(0));
      indent += 2;
      for (const auto& [var, values] : valuation) {
        os << std::string(indent, ' ')
           << fmt::format(
                  "\'{}\' at line {}: {}\n",
                  metadata.GetName(var).value_or("anon.var"),
                  metadata.GetLine(var).value_or(0),
                  absl::StrJoin(values | std::views::transform(
                                             [](const Literal* literal) {
                                               return literal->ToString();
                                             }),
                                ", "));
      }
      indent -= 2;
    }
  } else {
    os << "null\n";
  }
}

}  // namespace brick
