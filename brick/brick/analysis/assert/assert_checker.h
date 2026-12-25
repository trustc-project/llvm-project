//
// Created by Xiao Guo on 2026/10/29.
//

#ifndef BRICK_ANALYSIS_ASSERT_ASSERT_CHECKER_H_
#define BRICK_ANALYSIS_ASSERT_ASSERT_CHECKER_H_

#include <list>
#include <memory>
#include <stack>

#include "brick/analysis/analysis.h"
#include "brick/analysis/assert/violation.h"
#include "brick/smt/solver.h"
#include "brick/utils/graph/traversal.h"

namespace brick {
class ICFG;

class AssertChecker : public AbstractAnalysis<AssertChecker, Violation>,
                      public graph::Traversal<const BasicBlock*>::Visitor {
 public:
  explicit AssertChecker(const AnalysisOptions& opts);

  [[nodiscard]] static const std::string& Identifier();

  [[nodiscard]] static const absl::flat_hash_set<std::string>& AvailableOpts();

  void Run(Program&) override;
  void PrintResult(std::ostream&) const override;

  std::optional<const Violation*> GetResult() override {
    return violation_ ? std::optional(violation_.get()) : std::nullopt;
  }

  graph::TravAction Discover(const BasicBlock* const& bb) override;
  graph::TravAction Advance(const BasicBlock* const& source,
                            const BasicBlock* const& target) override;
  graph::TravAction Reverse(const BasicBlock* const& source,
                            const BasicBlock* const& target) override;
  graph::TravAction Finish(const BasicBlock* const& bb) override;

 private:
  static constexpr unsigned kDefaultBound_ = 1000;
  std::unique_ptr<Violation> violation_;

  const ICFG* icfg_ = nullptr;
  const Program* program_ = nullptr;

  std::unique_ptr<Solver> solver_;
  std::list<const BasicBlock*> curr_path_;
  std::stack<const BasicBlock*> call_site_stack_;
  std::stack<unsigned> active_seg_lengths_;
  std::stack<unsigned> inactive_seg_lengths_;

  absl::flat_hash_map<const BasicBlock*, unsigned> loop_header_cnt_;
  std::optional<unsigned> loop_bound_;
};
}  // namespace brick

#endif  // BRICK_ANALYSIS_ASSERT_ASSERT_CHECKER_H_
