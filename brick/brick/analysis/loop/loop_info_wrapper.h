//
// Created by Xiao Guo on 2026/10/21.
//

#ifndef BRICK_ANALYSIS_LOOP_LOOP_INFO_WRAPPER_H_
#define BRICK_ANALYSIS_LOOP_LOOP_INFO_WRAPPER_H_

#include <memory>

#include "brick/analysis/analysis.h"
#include "brick/analysis/loop/loop_info.h"

namespace brick {

class LoopInfoWrapper final
    : public AbstractAnalysis<LoopInfoWrapper, LoopInfo> {
 public:
  explicit LoopInfoWrapper(const AnalysisOptions& opts)
      : AbstractAnalysis(opts) {}
  void Run(Program&) override;
  [[nodiscard]] static const std::string& Identifier();

  [[nodiscard]] static const absl::flat_hash_set<std::string>& AvailableOpts();

  std::optional<const LoopInfo*> GetResult() override {
    return loop_info_ ? std::optional(loop_info_.get()) : std::nullopt;
  }

  void PrintResult(std::ostream&) const override;

 private:
  std::unique_ptr<LoopInfo> loop_info_;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_LOOP_LOOP_INFO_WRAPPER_H_
