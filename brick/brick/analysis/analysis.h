//
// Created by xiaoguo on 11/21/25.
//

#ifndef BRICK_ANALYSIS_ANALYSIS_H_
#define BRICK_ANALYSIS_ANALYSIS_H_

#include "absl/container/flat_hash_set.h"
#include "brick/analysis/analysis_options.h"

namespace brick {

class Program;

class Analysis {
 public:
  explicit Analysis(AnalysisOptions options) : options_(std::move(options)) {}
  virtual ~Analysis() = default;
  [[nodiscard]] virtual const std::string& GetIdentifier() const = 0;
  [[nodiscard]] virtual const absl::flat_hash_set<std::string>&
  GetAvailableOpts() const = 0;
  [[nodiscard]] const AnalysisOptions& GetOptions() const { return options_; }

  virtual void Run(Program&) = 0;
  virtual std::optional<const void*> GetGenericResult() = 0;
  virtual void PrintResult(std::ostream&) const = 0;

 protected:
  AnalysisOptions options_;
};

template <typename AnalysisType, typename ResultType>
class AbstractAnalysis : public Analysis {
 public:
  using Result = ResultType;
  explicit AbstractAnalysis(const AnalysisOptions& options)
      : Analysis(options) {}
  virtual std::optional<const Result*> GetResult() = 0;
  [[nodiscard]] const std::string& GetIdentifier() const override {
    return AnalysisType::Identifier();
  }
  [[nodiscard]] const absl::flat_hash_set<std::string>& GetAvailableOpts()
      const override {
    return AnalysisType::AvailableOpts();
  }

  std::optional<const void*> GetGenericResult() override {
    auto result = GetResult();
    if (result.has_value()) {
      return static_cast<const void*>(*result);
    }
    return std::nullopt;
    // return GetResult().and_then(
    //     [](const Result* result) -> std::optional<const void*> {
    //       return static_cast<const void*>(result);
    //     });
  }
};

template <typename T>
concept ConcreteAnalysis = requires() {
  std::is_base_of_v<AbstractAnalysis<T, typename T::Result>, T>;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ANALYSIS_H_
