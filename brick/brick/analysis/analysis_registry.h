//
// Created by xiaoguo on 11/22/25.
//

#ifndef BRICK_ANALYSIS_ANALYSIS_REGISTRY_H_
#define BRICK_ANALYSIS_ANALYSIS_REGISTRY_H_

#include <functional>
#include <memory>

#include "brick/analysis/analysis.h"
#include "brick/analysis/analysis_options.h"

namespace brick {

class AnalysisRegistry {
 public:
  using Creator =
      std::function<std::unique_ptr<Analysis>(const AnalysisOptions&)>;

  template <ConcreteAnalysis AnalysisType>
  static bool RegisterAnalysis() {
    return creators_
        .try_emplace(AnalysisType::Identifier(),
                     [](const AnalysisOptions& opts) {
                       return std::unique_ptr<Analysis>(new AnalysisType(opts));
                     })
        .second;
  }

  static bool Contains(const std::string& identifier) {
    return creators_.contains(identifier);
  }

  static std::optional<std::unique_ptr<Analysis>> CreateAnalysis(
      const std::string& id, const AnalysisOptions& opts) {
    if (auto const it = creators_.find(id); it != creators_.end()) {
      return it->second(opts);
    }
    return std::nullopt;
  }

  template <ConcreteAnalysis AnalysisType>
  static std::optional<std::unique_ptr<Analysis>> CreateAnalysis(
      const AnalysisOptions& opts) {
    return CreateAnalysis(AnalysisType::Identifier(), opts);
  }

 private:
  AnalysisRegistry() = default;

  static absl::flat_hash_map<std::string, Creator> creators_;
};

template <ConcreteAnalysis AnalysisType>
struct AnalysisRegister {
  AnalysisRegister() { AnalysisRegistry::RegisterAnalysis<AnalysisType>(); }
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ANALYSIS_REGISTRY_H_
