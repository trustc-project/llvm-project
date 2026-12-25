//
// Created by xiao on 12/9/25.
//

#ifndef BRICK_CONFIG_CONFIG_H_
#define BRICK_CONFIG_CONFIG_H_

#include <string>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "brick/analysis/analysis_options.h"
#include "brick/frontend/frontend_factory.h"

namespace brick {

class Cmdline;

class Config {
 public:
  explicit Config(const Cmdline&);

  [[nodiscard]] const absl::flat_hash_set<std::string>& GetFilePaths() const {
    return file_paths_;
  }
  void SetFilePaths(const absl::flat_hash_set<std::string>& file_paths) {
    file_paths_ = file_paths;
  }

  [[nodiscard]] Language GetLanguage() const { return language_; }
  void SetLanguage(const Language language) { language_ = language; }

  [[nodiscard]] auto Analyses() const { return analyses_ | std::views::all; }
  void AddAnalysis(const std::string& id, const AnalysisOptions& options) {
    analyses_.emplace_back(id, options);
  }

 private:
  absl::flat_hash_set<std::string> file_paths_;
  Language language_ = kC;
  std::vector<std::pair<std::string, AnalysisOptions>> analyses_;
};

}  // namespace brick

#endif  // BRICK_CONFIG_CONFIG_H_
