//
// Created by xiao on 4/21/26.
//

#ifndef BRICK_ANALYSIS_ANALYSIS_OPTIONS_H_
#define BRICK_ANALYSIS_ANALYSIS_OPTIONS_H_

#include <string>

#include "absl/container/flat_hash_map.h"

namespace brick {

class AnalysisOptions {
 public:
  template <typename T>
  void Set(const std::string& key, const T& value) {
    std::ostringstream oss;
    oss << value;
    options_[key] = oss.str();
  }

  [[nodiscard]] bool Has(const std::string& key) const {
    return options_.contains(key);
  }

  template <typename T>
  std::optional<T> Get(const std::string& key) const {
    const auto it = options_.find(key);
    if (it == options_.end()) {
      return std::nullopt;
    }

    std::istringstream iss(it->second);
    T result;
    iss >> result;
    return result;
  }

  [[nodiscard]] std::optional<std::string_view> Get(
      const std::string& key) const {
    if (const auto it = options_.find(key); it == options_.end()) {
      return std::nullopt;
    } else {
      return it->second;
    }
  }

  void Merge(const AnalysisOptions& other, const bool overwrite = false) {
    for (const auto& [key, value] : other.options_) {
      if (overwrite || options_.find(key) == options_.end()) {
        options_[key] = value;
      }
    }
  }

 private:
  absl::flat_hash_map<std::string, std::string> options_;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ANALYSIS_OPTIONS_H_
