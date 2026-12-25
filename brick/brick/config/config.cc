//
// Created by xiao on 12/9/25.
//

#include "brick/config/config.h"

#include "absl/log/log.h"
#include "brick/analysis/analysis_registry.h"
#include "brick/config/cmdline.h"
#include "fmt/format.h"

namespace brick {

Config::Config(const Cmdline& cmdline) {
  file_paths_ = cmdline.GetFilePaths();
  language_ = cmdline.GetLanguage();

  // TODO: improve efficiency
  AnalysisOptions shared_opts;
  for (auto& [key, value] : cmdline.GetSharedOptions()) {
    shared_opts.Set(key, value);
  }

  for (auto& [id, opts] : cmdline.GetAnalyses()) {
    if (AnalysisRegistry::Contains(id)) {
      AnalysisOptions options;
      for (auto& [key, value] : opts) {
        options.Set(key, value);
      }
      options.Merge(shared_opts, false);
      analyses_.emplace_back(id, options);
    } else {
      LOG(WARNING) << fmt::format(
          R"(The analysis "{}" has not been registered, thus being dropped)",
          id);
    }
  }
}

}  // namespace brick
