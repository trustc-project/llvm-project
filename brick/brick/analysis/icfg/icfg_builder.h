//
// Created by xiaoguo on 11/21/25.
//

#ifndef BRICK_ANALYSIS_ICFG_ICFG_BUILDER_H_
#define BRICK_ANALYSIS_ICFG_ICFG_BUILDER_H_

#include <list>
#include <memory>

#include "brick/analysis/analysis.h"
#include "brick/analysis/icfg/icfg.h"

namespace brick {
class DeclExpr;

class Function;
class GlobalVariable;
class CallExpr;

class IcfgBuilder final : public AbstractAnalysis<IcfgBuilder, ICFG> {
 public:
  explicit IcfgBuilder(const AnalysisOptions& opts);

  [[nodiscard]] static const std::string& Identifier();

  [[nodiscard]] static const absl::flat_hash_set<std::string>& AvailableOpts();

  void Run(Program&) override;

  std::optional<const ICFG*> GetResult() override {
    return icfg_ ? std::optional(icfg_.get()) : std::nullopt;
  }
  void PrintResult(std::ostream&) const override;

 private:
  absl::flat_hash_map<CallExpr*, std::pair<BasicBlock*, BasicBlock*>>
  UnwrapFunction(Function* fn);

  std::unique_ptr<ICFG> icfg_;
  const Program* program_ = nullptr;

  absl::flat_hash_set<std::string> blackbox_fns_;
  absl::flat_hash_map<Value*, Value*> local_var_map_;
  absl::flat_hash_map<const BasicBlock*, std::list<BasicBlock*>> bb_map_;
};
}  // namespace brick

#endif  // BRICK_ANALYSIS_ICFG_ICFG_BUILDER_H_
