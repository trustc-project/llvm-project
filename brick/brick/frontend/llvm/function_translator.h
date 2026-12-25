//
// Created by xiaoguo on 11/6/25.
//

#ifndef BRICK_FRONTEND_LLVM_FUNCTION_TRANSLATOR_H_
#define BRICK_FRONTEND_LLVM_FUNCTION_TRANSLATOR_H_

#include "absl/container/flat_hash_map.h"

namespace llvm {

class Function;
class BasicBlock;
class Value;
class GlobalVariable;

}  // namespace llvm

namespace brick {
class Metadata;

class GlobalVariable;
class Function;
class BasicBlock;
class Expr;

class FunctionTranslator {
 public:
  [[nodiscard]] static Function *Declare(const llvm::Function &);
  static void Define(
      llvm::Function &,
      const absl::flat_hash_map<const llvm::GlobalVariable *, GlobalVariable *>
          &,
      const absl::flat_hash_map<const llvm::Function *, Function *> &,
      Metadata &);

 private:
  // static void ConvertConstExprToInstr(llvm::Function &);
  [[nodiscard]] static absl::flat_hash_map<const llvm::BasicBlock *,
                                           BasicBlock *>
  AllocateBasicBlocks(const llvm::Function &);

  [[nodiscard]] static absl::flat_hash_map<const llvm::Value *, Expr *>
  InitLocalVarMap(const llvm::Function &, Function &);
};

}  // namespace brick

#endif  // BRICK_FRONTEND_LLVM_FUNCTION_TRANSLATOR_H_
