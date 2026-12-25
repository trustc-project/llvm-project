//
// Created by xiao on 4/14/26.
//

#include "brick/config/cmdline.h"

#include "CLI/CLI.hpp"
#include "absl/log/log.h"
#include "absl/strings/str_split.h"
#include "fmt/format.h"

namespace brick {

Cmdline Cmdline::Parse(const int argc, char* argv[]) {
  Cmdline cmdline;
  CLI::App brick;

  // brick.add_flag("-v,--verbose", cmdline.verbose_);

  std::string lang;
  brick.add_option("-l,--lang", lang);

  // brick.add_option("-t,--timeout", cmdline.timeout_);

  brick.add_option("-f,--files", cmdline.file_paths_)
      ->delimiter(',')
      ->required()
      ->check(CLI::ExistingFile);

  brick.add_option("--config", cmdline.config_filepath_)
      ->check(CLI::ExistingFile);

  brick.add_option_function<std::string>(
      "--opts,--analysis-options", [&cmdline](const std::string& str) {
        cmdline.shared_opts_ = ParseOptions(str);
      });

  brick.add_option("-a,--analysis")
      ->required(true)
      ->take_all()
      ->each([&cmdline](const std::string& str) {
        if (const auto result = ParseAnalysis(str); result.has_value()) {
          cmdline.analyses_.emplace(result->first, result->second);
        } else {
          LOG(WARNING) << fmt::format(
              R"(The "--analysis" value "{}" cannot be parsed, thus being dropped)",
              str);
        }
      });

  try {
    brick.parse(argc, argv);
  } catch (const CLI::CallForHelp&) {
    PrintHelp();
    exit(EXIT_SUCCESS);
  } catch (const CLI::ParseError&) {
    std::cerr << "Error parsing command line options. Please check the usage "
                 "as follows."
              << std::endl;
    PrintHelp(std::cerr);
    exit(EXIT_FAILURE);
  }
  if (lang.empty()) {
    LOG(INFO) << "The language is not specified, which will be inferred "
                 "according to the files";
    if (const auto result = ParseFileType(*cmdline.file_paths_.begin());
        result.has_value()) {
      cmdline.language_ = result.value();
    } else {
      LOG(ERROR) << "No valid language can be inferred.";
      exit(EXIT_FAILURE);
    }
  } else {
    if (const auto result = ParseLanguage(lang); result.has_value()) {
      cmdline.language_ = result.value();
    } else {
      LOG(ERROR) << "The specified language is not supported.";
      exit(EXIT_FAILURE);
    }
  }

  return cmdline;
}

std::optional<
    std::pair<std::string, absl::flat_hash_map<std::string, std::string>>>
Cmdline::ParseAnalysis(const std::string_view str) {
  using namespace std;
  switch (const std::vector<std::string> id_opts =
              absl::StrSplit(str, absl::MaxSplits('=', 2));
          id_opts.size()) {
    case 1:
      return id_opts[0].empty()
                 ? nullopt
                 : optional(pair<string, absl::flat_hash_map<string, string>>(
                       id_opts[0], {}));
    case 2:
      return id_opts[0].empty()
                 ? nullopt
                 : optional(pair(id_opts[0], ParseOptions(id_opts[1])));
    default:
      return nullopt;
  }
}

absl::flat_hash_map<std::string, std::string> Cmdline::ParseOptions(
    const std::string_view str) {
  absl::flat_hash_map<std::string, std::string> options;
  for (const auto opt : absl::StrSplit(str, ';', absl::SkipEmpty())) {
    if (const std::vector<std::string_view> key_value =
            absl::StrSplit(opt, absl::MaxSplits(':', 2));
        key_value.size() == 2 && !key_value[0].empty() && !key_value[1].empty())
      options.try_emplace(key_value[0], key_value[1]);
    else
      LOG(WARNING) << fmt::format(
          R"(The option "{}" cannot be parsed, thus being dropped)", opt);
  }
  return options;
}

std::optional<Language> Cmdline::ParseFileType(
    const std::string_view filepath) {
  if (const auto last_dot = filepath.find_last_of('.');
      last_dot != std::string_view::npos) {
    const auto ext = filepath.substr(last_dot + 1);
    static absl::flat_hash_map<std::string_view, Language> kExtMap = {
        {"c", kC}, {"i", kC}, {"bc", kLlvm}, {"ll", kLlvm}};
    if (const auto it = kExtMap.find(ext); it != kExtMap.end())
      return it->second;
  }
  return std::nullopt;
}

std::optional<Language> Cmdline::ParseLanguage(const std::string_view str) {
  static absl::flat_hash_map<std::string_view, Language> kLangMap = {
      {"c", kC}, {"C", kC}, {"llvm", kLlvm}, {"LLVM", kLlvm}};
  if (const auto it = kLangMap.find(str); it != kLangMap.end())
    return it->second;
  return std::nullopt;
}

void Cmdline::PrintHelp(std::ostream& os) {
  os << R"(USAGE: brick [options]
OPTIONS:
  -h, --help                    Print the help message and exit.
  -f, --files                   Files to be analyzed, separated with ','.
  --opts, --analysis-options    Shared options for all analyses, specified by '<key>:<value>[;<key>:<value>...]'. If a value has multiple terms, separate them with ','.
  -a, --analysis                An analysis to be executed, specified by '<analysis-id>=<analysis-options>'. '<analysis-options>' will overwrite the options specified by '--analysis-opts'.
  -l, --lang                    Specify the language. If absent, the program will try to generate it according to the first file. Current supported languages are C and LLVM.
)";
}

}  // namespace brick
