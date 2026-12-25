//
// Created by xiao on 12/18/25.
//

#ifndef BRICK_ANALYSIS_REACH_REACHABILITY_ANALYZER_H_
#define BRICK_ANALYSIS_REACH_REACHABILITY_ANALYZER_H_

#include <list>
#include <memory>
#include <stack>

#include "brick/analysis/analysis.h"
#include "brick/analysis/reach/reachability.h"
#include "brick/smt/solver.h"
#include "brick/utils/graph/traversal.h"

namespace brick {

class ICFG;

class ReachabilityAnalyzer
    : public AbstractAnalysis<ReachabilityAnalyzer, Reachability>,
      public graph::Traversal<const BasicBlock*>::Visitor {
 public:
  explicit ReachabilityAnalyzer(const AnalysisOptions& opts);

  [[nodiscard]] static const std::string& Identifier();

  [[nodiscard]] static const absl::flat_hash_set<std::string>& AvailableOpts();

  void Run(Program&) override;
  void PrintResult(std::ostream&) const override;

  std::optional<const Reachability*> GetResult() override {
    return reachability_ ? std::optional(reachability_.get()) : std::nullopt;
  }

  graph::TravAction Discover(const BasicBlock* const& bb) override;
  graph::TravAction Advance(const BasicBlock* const& source,
                            const BasicBlock* const& target) override;
  graph::TravAction Reverse(const BasicBlock* const& source,
                            const BasicBlock* const& target) override;
  graph::TravAction Finish(const BasicBlock* const& bb) override;

 private:
  static constexpr unsigned kDefaultBound_ = 1000;
  std::unique_ptr<Reachability> reachability_;

  const ICFG* icfg_ = nullptr;
  const Program* program_ = nullptr;

  std::unique_ptr<Solver> solver_;
  // TODO: change the type of targets to BasicBlock
  absl::flat_hash_set<std::string> targets_;
  std::list<const BasicBlock*> curr_path_;
  std::stack<const BasicBlock*> call_site_stack_;
  std::stack<unsigned> active_seg_lengths_;
  std::stack<unsigned> inactive_seg_lengths_;

  absl::flat_hash_map<const BasicBlock*, unsigned> loop_header_cnt_;
  std::optional<unsigned> loop_bound_;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_REACH_REACHABILITY_ANALYZER_H_
