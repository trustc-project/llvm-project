//
// Created by xiaog on 11/6/25.
//

#ifndef BRICK_FRONTEND_LLVM_INSTR_TRANSLATOR_H_
#define BRICK_FRONTEND_LLVM_INSTR_TRANSLATOR_H_

#include "absl/container/flat_hash_map.h"
#include "llvm/IR/Constants.h"

namespace llvm {
class InsertValueInst;
class ExtractValueInst;
class InvokeInst;
class SelectInst;
class FreezeInst;

class BasicBlock;
class Instruction;
class CallInst;
class Value;
class CmpInst;
class ReturnInst;
class BinaryOperator;
class AllocaInst;
class LoadInst;
class StoreInst;
class GetElementPtrInst;
class CastInst;
class GlobalVariable;
class Function;

}  // namespace llvm

namespace brick {
class InsertValueExpr;
class ExtractValueExpr;
class SelectExpr;

class AllocaExpr;
class LoadExpr;
class StoreExpr;
class GetElemPtrExpr;
class CastExpr;
class ArithExpr;
class CallExpr;
class CmpExpr;
class DeclExpr;
class ReturnExpr;
class Function;
class Expr;
class Value;
class GlobalVariable;

class InstrTranslator {
 public:
  InstrTranslator(const absl::flat_hash_map<const llvm::GlobalVariable *,
                                            GlobalVariable *> &global_map,
                  const absl::flat_hash_map<const llvm::Function *, Function *>
                      &function_map)
      : global_map_(global_map), function_map_(function_map) {}

  [[nodiscard]] Expr *Translate(
      const llvm::Instruction *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] CmpExpr *Translate(
      const llvm::CmpInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] ReturnExpr *Translate(
      const llvm::ReturnInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] ArithExpr *Translate(
      const llvm::BinaryOperator *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] AllocaExpr *Translate(
      const llvm::AllocaInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] LoadExpr *Translate(
      const llvm::LoadInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] StoreExpr *Translate(
      const llvm::StoreInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] GetElemPtrExpr *Translate(
      const llvm::GetElementPtrInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] CastExpr *Translate(
      const llvm::CastInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] SelectExpr *Translate(
      const llvm::SelectInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  // [[nodiscard]] CastExpr *Translate(
  //     const llvm::FreezeInst *,
  //     const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] ExtractValueExpr *Translate(
      const llvm::ExtractValueInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;
  [[nodiscard]] InsertValueExpr *Translate(
      const llvm::InsertValueInst *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;

  [[nodiscard]] Value *Map(
      const llvm::Value *,
      const absl::flat_hash_map<const llvm::Value *, Expr *> &) const;

 private:
  const absl::flat_hash_map<const llvm::GlobalVariable *, GlobalVariable *>
      &global_map_;
  const absl::flat_hash_map<const llvm::Function *, Function *> &function_map_;
  // const absl::flat_hash_map<const llvm::BasicBlock *, BasicBlock *>
  //     &basic_block_map_;
};

}  // namespace brick

#endif  // BRICK_FRONTEND_LLVM_INSTR_TRANSLATOR_H_
