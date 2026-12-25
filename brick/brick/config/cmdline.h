//
// Created by xiao on 4/14/26.
//

#ifndef BRICK_CONFIG_CMDLINE_H_
#define BRICK_CONFIG_CMDLINE_H_

#include <iostream>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "brick/frontend/frontend_factory.h"

namespace brick {

class Cmdline {
 public:
  static Cmdline Parse(int argc, char* argv[]);
  static void PrintHelp(std::ostream& = std::cout);

  [[nodiscard]] auto& GetFilePaths() const { return file_paths_; }
  [[nodiscard]] auto GetLanguage() const { return language_; }

  [[nodiscard]] auto& GetAnalyses() const { return analyses_; }
  [[nodiscard]] auto& GetSharedOptions() const { return shared_opts_; }

  [[nodiscard]] auto& GetConfigFilepath() const { return config_filepath_; }

 private:
  static absl::flat_hash_map<std::string, std::string> ParseOptions(
      std::string_view);
  static std::optional<
      std::pair<std::string, absl::flat_hash_map<std::string, std::string>>>
      ParseAnalysis(std::string_view);
  static std::optional<Language> ParseFileType(std::string_view);
  static std::optional<Language> ParseLanguage(std::string_view);

  absl::flat_hash_set<std::string> file_paths_;
  Language language_ = kC;
  absl::flat_hash_map<std::string,
                      absl::flat_hash_map<std::string, std::string>>
      analyses_;
  absl::flat_hash_map<std::string, std::string> shared_opts_;
  std::string config_filepath_;
};

}  // namespace brick

#endif  // BRICK_CONFIG_CMDLINE_H_
