//
// Created by xiaoguo on 10/26/25.
//

#include "brick/frontend//llvm/llvm_frontend.h"

#include <memory>

#include "brick/frontend/llvm/converter.h"
#include "brick/frontend/llvm/function_translator.h"
#include "brick/ir/function.h"
#include "brick/ir/global_variable.h"
#include "llvm/Analysis/CGSCCPassManager.h"
#include "llvm/Analysis/LoopAnalysisManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Transforms/Scalar/LoopRotation.h"

namespace brick {

std::unique_ptr<Program> LlvmFrontend::BuildIr(
    const absl::flat_hash_set<std::string> &file_paths) {
  using namespace std;
  using namespace llvm;

  absl::flat_hash_set<Module *> modules;

  LLVMContext llvm_ctx;
  SMDiagnostic err;
  for (auto const &path : file_paths) {
    auto mod = parseIRFile(path, err, llvm_ctx);
    assert(mod);
    modules.emplace(mod.release());
  }

  auto program = BuildIr(modules);

  for (auto const mod : modules) {
    delete mod;
  }
  return std::move(program);
}

std::unique_ptr<Program> LlvmFrontend::BuildIr(
    const absl::flat_hash_set<llvm::Module *> &modules) {
  using namespace std;

  for (auto mod : modules) {
    Preprocess(*mod);
    // llvm::outs() << *mod;
  }

  absl::flat_hash_map<string, GlobalVariable *> name_to_global;
  absl::flat_hash_set<GlobalVariable *> globals;
  absl::flat_hash_map<const llvm::GlobalVariable *, GlobalVariable *>
      global_map;

  absl::flat_hash_map<string, Function *> name_to_fn;
  absl::flat_hash_set<Function *> functions;
  absl::flat_hash_map<const llvm::Function *, Function *> function_map;

  // 处理 Module 内定义（Definition）
  for (const auto mod : modules) {
    for (auto &llvm_global : mod->globals()) {
      if (!llvm_global.isDeclaration()) {
        auto global =
            new GlobalVariable(llvm_global.getName().str(),
                               Converter::Convert(llvm_global.getValueType()));
        const bool success =
            name_to_global.try_emplace(global->GetName(), global).second;
        assert(success);
        globals.emplace(global);
        global_map.emplace(&llvm_global, global);
      }
    }

    for (auto &llvm_fn : mod->functions()) {
      if (!llvm_fn.isDeclaration()) {
        auto fn = FunctionTranslator::Declare(llvm_fn);
        const bool success = name_to_fn.try_emplace(fn->GetName(), fn).second;
        assert(success);
        functions.emplace(fn);
        function_map.emplace(&llvm_fn, fn);
      }
    }
  }

  // 处理 Module 内声明（Declaration）
  for (const auto mod : modules) {
    for (auto &llvm_global : mod->globals()) {
      if (llvm_global.isDeclaration()) {
        assert(!llvm_global.hasInitializer());
        auto global =
            new GlobalVariable(llvm_global.getName().str(),
                               Converter::Convert(llvm_global.getValueType()));
        auto [it, success] =
            name_to_global.try_emplace(global->GetName(), global);
        if (success) {
          globals.emplace(global);
        } else {
          assert(it->second->GetValueType()->Equals(*global->GetValueType()));
          delete global;
        }
        global_map.emplace(&llvm_global, it->second);
      }
    }

    for (auto &llvm_fn : mod->functions()) {
      // Debug intrinsics take metadata operands, which are not representable
      // in the brick IR; skip them entirely.
      if (llvm_fn.getName().startswith("llvm.dbg.")) continue;
      if (llvm_fn.isDeclaration()) {
        auto fn = FunctionTranslator::Declare(llvm_fn);
        auto [it, success] = name_to_fn.try_emplace(fn->GetName(), fn);
        if (success) {
          functions.emplace(fn);
        } else {
          assert(fn->GetFunctionType()->Equals(*it->second->GetFunctionType()));
          delete fn;
        }
        function_map.emplace(&llvm_fn, it->second);
      }
    }
  }

  for (auto [llvm_global, global] : global_map) {
    if (llvm_global->hasInitializer()) {
      const auto initializer = llvm_global->getInitializer();
      assert(!global->GetInitializer().has_value());
      global->SetInitializer(
          Converter::Convert(initializer, global_map, function_map));
    }
  }

  Metadata metadata;
  for (auto const mod : modules) {
    for (auto &fn : *mod) {
      FunctionTranslator::Define(fn, global_map, function_map, metadata);
    }
  }

  return make_unique<Program>(globals, functions, metadata);
}

void LlvmFrontend::Preprocess(llvm::Module &module) {
  using namespace llvm;
  // Create the analysis managers.
  // These must be declared in this order so that they are destroyed in the
  // correct order due to inter-analysis-manager references.
  LoopAnalysisManager loop_analysis_mgr;
  FunctionAnalysisManager fn_analysis_mgr;
  CGSCCAnalysisManager cgscc_analysis_mgr;
  ModuleAnalysisManager mod_analysis_mgr;

  // Create the new pass manager builder.
  // Take a look at the PassBuilder constructor parameters for more
  // customization, e.g. specifying a TargetMachine or various debugging
  // options.
  PipelineTuningOptions pto;
  pto.LoopVectorization = false;
  pto.SLPVectorization = false;
  PassBuilder pass_builder(nullptr, pto);

  // Register all the basic analyses with the managers.
  pass_builder.registerModuleAnalyses(mod_analysis_mgr);
  pass_builder.registerCGSCCAnalyses(cgscc_analysis_mgr);
  pass_builder.registerFunctionAnalyses(fn_analysis_mgr);
  pass_builder.registerLoopAnalyses(loop_analysis_mgr);
  pass_builder.crossRegisterProxies(loop_analysis_mgr, fn_analysis_mgr,
                                    cgscc_analysis_mgr, mod_analysis_mgr);

  ModulePassManager mod_pass_mgr =
      pass_builder.buildPerModuleDefaultPipeline(OptimizationLevel::O2);
  mod_pass_mgr.run(module, mod_analysis_mgr);
}
}  // namespace brick