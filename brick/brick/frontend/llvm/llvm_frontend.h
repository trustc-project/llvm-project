//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_FRONTEND_LLVM_FRONTEND_H_
#define BRICK_FRONTEND_LLVM_FRONTEND_H_

#include "absl/container/flat_hash_set.h"
#include "brick/frontend/frontend.h"
namespace llvm {

class Module;

}

namespace brick {

class LlvmFrontend final : public Frontend {
 public:
  static std::unique_ptr<Program> BuildIr(
      const absl::flat_hash_set<llvm::Module*>&);

  std::unique_ptr<Program> BuildIr(
      const absl::flat_hash_set<std::string>&) override;

 private:
  static void Preprocess(llvm::Module&);
};

}  // namespace brick

#endif  // BRICK_FRONTEND_LLVM_FRONTEND_H_
