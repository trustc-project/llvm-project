//
// Created by xiaoguo on 10/26/25.
//

#include "brick/analysis/analysis_registry.h"
#include "brick/config/cmdline.h"
#include "brick/config/config.h"
#include "brick/ir_printer/program_printer.h"

static void Run(const brick::Config& config) {
  using namespace brick;

  auto const ir_builder = FrontendFactory::Create(config.GetLanguage());
  auto const program = ir_builder->BuildIr(config.GetFilePaths());
  // ProgramPrinter::Print(*program);
  for (const auto& [id, opts] : config.Analyses()) {
    const auto analysis = AnalysisRegistry::CreateAnalysis(id, opts).value();
    analysis->Run(*program);
    analysis->PrintResult(std::cout);
  }
}

int main(const int argc, char* argv[]) {
  // using namespace std;
  // absl::AddLogSink(brick::StdoutSink::Get());
  // absl::InitializeLog();
  auto const cmdline = brick::Cmdline::Parse(argc, argv);
  brick::Config const config(cmdline);
  Run(config);
  return 0;
}
