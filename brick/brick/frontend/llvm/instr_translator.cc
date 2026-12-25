//
// Created by xiaog on 11/6/25.
//

#include "brick/frontend/llvm/instr_translator.h"

#include "brick/frontend/llvm/converter.h"
#include "brick/ir/exprs.h"
#include "brick/ir/function.h"
#include "brick/ir/global_variable.h"
#include "brick/ir/literals/integer.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Instructions.h"

namespace brick {

Expr* InstrTranslator::Translate(
    const llvm::Instruction* instr,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  if (isa<CallInst>(instr)) {
    assert(0);
  }
  if (isa<UnreachableInst>(instr) || isa<BranchInst>(instr) ||
      isa<SwitchInst>(instr) || isa<ResumeInst>(instr)) {
    return nullptr;
  }
  if (isa<PHINode>(instr)) {
    assert(0);
  }
  if (const auto cmp = dyn_cast<CmpInst>(instr)) {
    return Translate(cmp, local_var_map);
  }
  if (const auto ret = dyn_cast<ReturnInst>(instr)) {
    return Translate(ret, local_var_map);
  }
  if (const auto binary = dyn_cast<BinaryOperator>(instr)) {
    return Translate(binary, local_var_map);
  }
  if (const auto alloca = dyn_cast<AllocaInst>(instr)) {
    return Translate(alloca, local_var_map);
  }
  if (const auto load = dyn_cast<LoadInst>(instr)) {
    return Translate(load, local_var_map);
  }
  if (const auto store = dyn_cast<StoreInst>(instr)) {
    return Translate(store, local_var_map);
  }
  if (const auto gep = dyn_cast<GetElementPtrInst>(instr)) {
    return Translate(gep, local_var_map);
  }
  if (const auto cast = dyn_cast<CastInst>(instr)) {
    return Translate(cast, local_var_map);
  }
  if (isa<InvokeInst>(instr)) {
    assert(0);
  }
  if (const auto extract_value = dyn_cast<ExtractValueInst>(instr)) {
    return Translate(extract_value, local_var_map);
  }
  if (const auto insert_value = dyn_cast<InsertValueInst>(instr)) {
    return Translate(insert_value, local_var_map);
  }
  // if (isa<LandingPadInst>(instr)) {
  //   return new DeclExpr(Converter::Convert(instr->getType()));  //
  //   placeholder
  // }
  if (const auto select = dyn_cast<SelectInst>(instr)) {
    return Translate(select, local_var_map);
  }
  // if (const auto freeze = dyn_cast<FreezeInst>(instr)) {
  //   return Translate(freeze, local_var_map);
  // }

  errs() << *instr << "\n";
  assert(0 && "unsupported llvm::Instruction");
}

CmpExpr* InstrTranslator::Translate(
    const llvm::CmpInst* cmp,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;
  static const absl::flat_hash_map<CmpInst::Predicate, CmpExpr::Predicate>
      kPredicateMap = {{CmpInst::ICMP_EQ, CmpExpr::kICmpEq},
                       {CmpInst::ICMP_NE, CmpExpr::kICmpNe},
                       // Unsigned comparisons
                       {CmpInst::ICMP_ULT, CmpExpr::kICmpULt},
                       {CmpInst::ICMP_UGE, CmpExpr::kICmpUGe},
                       {CmpInst::ICMP_UGT, CmpExpr::kICmpUGt},
                       {CmpInst::ICMP_ULE, CmpExpr::kICmpULe},

                       // Signed comparisons
                       {CmpInst::ICMP_SLT, CmpExpr::kICmpSLt},
                       {CmpInst::ICMP_SGT, CmpExpr::kICmpSGt},
                       {CmpInst::ICMP_SGE, CmpExpr::kICmpSGe},
                       {CmpInst::ICMP_SLE, CmpExpr::kICmpSLe},

                       // Unordered comparisons
                       {CmpInst::FCMP_UEQ, CmpExpr::kFCmpUEq},
                       {CmpInst::FCMP_UGT, CmpExpr::kFCmpUGt},
                       {CmpInst::FCMP_UGE, CmpExpr::kFCmpUGe},
                       {CmpInst::FCMP_ULT, CmpExpr::kFCmpULt},
                       {CmpInst::FCMP_ULE, CmpExpr::kFCmpULe},
                       {CmpInst::FCMP_UNE, CmpExpr::kFCmpUNe},
                       // Ordered comparisons
                       {CmpInst::FCMP_OEQ, CmpExpr::kFCmpOEq},
                       {CmpInst::FCMP_ONE, CmpExpr::kFCmpONe},
                       {CmpInst::FCMP_OGT, CmpExpr::kFCmpOGt},
                       {CmpInst::FCMP_OGE, CmpExpr::kFCmpOGe},
                       {CmpInst::FCMP_OLT, CmpExpr::kFCmpOLt},
                       {CmpInst::FCMP_OLE, CmpExpr::kFCmpOLe}};
  const auto lhs = Map(cmp->getOperand(0), local_var_map),
             rhs = Map(cmp->getOperand(1), local_var_map);
  return new CmpExpr(lhs, rhs, kPredicateMap.at(cmp->getPredicate()));
}

ReturnExpr* InstrTranslator::Translate(
    const llvm::ReturnInst* ret,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;

  const auto ret_val = ret->getReturnValue();
  return new ReturnExpr(ret_val ? Map(ret_val, local_var_map) : nullptr);
}

ArithExpr* InstrTranslator::Translate(
    const llvm::BinaryOperator* binary,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  static const absl::flat_hash_map<BinaryOperator::BinaryOps, ArithExpr::Opcode>
      kOpcodeMap = {// Arithmetic Operators
                    {BinaryOperator::Add, ArithExpr::kAdd},
                    {BinaryOperator::Sub, ArithExpr::kSub},
                    {BinaryOperator::Mul, ArithExpr::kMul},
                    {BinaryOperator::SDiv, ArithExpr::kSDiv},
                    {BinaryOperator::UDiv, ArithExpr::kUDiv},
                    {BinaryOperator::SRem, ArithExpr::kSRem},
                    {BinaryOperator::URem, ArithExpr::kURem},
                    {BinaryOperator::FAdd, ArithExpr::kFAdd},
                    {BinaryOperator::FSub, ArithExpr::kFSub},
                    {BinaryOperator::FMul, ArithExpr::kFMul},
                    {BinaryOperator::FDiv, ArithExpr::kFDiv},
                    {BinaryOperator::FRem, ArithExpr::kFRem},

                    // Bitwise Operators
                    {BinaryOperator::Shl, ArithExpr::kShl},
                    {BinaryOperator::LShr, ArithExpr::kLShr},
                    {BinaryOperator::AShr, ArithExpr::kAShr},
                    {BinaryOperator::And, ArithExpr::kAnd},
                    {BinaryOperator::Or, ArithExpr::kOr},
                    {BinaryOperator::Xor, ArithExpr::kXor}};

  const auto lhs = Map(binary->getOperand(0), local_var_map),
             rhs = Map(binary->getOperand(1), local_var_map);
  return new ArithExpr(lhs, rhs, kOpcodeMap.at(binary->getOpcode()));
}

AllocaExpr* InstrTranslator::Translate(
    const llvm::AllocaInst* alloca,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  // llvm::outs() << *alloca->getAllocatedType() << "\n";
  // llvm::outs() << *alloca->getArraySize() << "\n";
  return new AllocaExpr(Converter::Convert(alloca->getAllocatedType()),
                        Map(alloca->getArraySize(), local_var_map));
}

LoadExpr* InstrTranslator::Translate(
    const llvm::LoadInst* load,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  return new LoadExpr(Converter::Convert(load->getType()),
                      Map(load->getPointerOperand(), local_var_map));
}

StoreExpr* InstrTranslator::Translate(
    const llvm::StoreInst* store,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  return new StoreExpr(Map(store->getValueOperand(), local_var_map),
                       Map(store->getPointerOperand(), local_var_map));
}

GetElemPtrExpr* InstrTranslator::Translate(
    const llvm::GetElementPtrInst* gep,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;

  vector<Value*> indices;
  for (const llvm::Value* idx : gep->indices()) {
    indices.emplace_back(Map(idx, local_var_map));
  }
  return new GetElemPtrExpr(Map(gep->getPointerOperand(), local_var_map),
                            Converter::Convert(gep->getSourceElementType()),
                            indices);
}

CastExpr* InstrTranslator::Translate(
    const llvm::CastInst* cast,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;

  static const absl::flat_hash_map<CastInst::CastOps, CastKind> kCastKindMap = {
      {CastInst::Trunc, kTrunc},       {CastInst::SExt, kSExt},
      {CastInst::ZExt, kZExt},         {CastInst::FPExt, kFPExt},
      {CastInst::PtrToInt, kPtrToInt}, {CastInst::IntToPtr, kIntToPtr},
      {CastInst::BitCast, kBitCast},   {CastInst::AddrSpaceCast, kBitCast},
  };

  const auto src = Map(cast->getOperand(0), local_var_map);
  const auto dest_type = Converter::Convert(cast->getDestTy());
  return new CastExpr(dest_type, src, kCastKindMap.at(cast->getOpcode()));
}

SelectExpr* InstrTranslator::Translate(
    const llvm::SelectInst* select,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;

  const auto cond = Map(select->getCondition(), local_var_map);
  const auto true_value = Map(select->getTrueValue(), local_var_map);
  const auto false_value = Map(select->getFalseValue(), local_var_map);
  return new SelectExpr(cond, true_value, false_value);
}

// CastExpr* InstrTranslator::Translate(
//     const llvm::FreezeInst* freeze,
//     const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map)
//     const {
//   return new CastExpr(Map(freeze->getOperand(0), local_var_map),
//                       Converter::Convert(freeze->getType()), kBitCast);
// }

ExtractValueExpr* InstrTranslator::Translate(
    const llvm::ExtractValueInst* extract_value,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;

  const auto type = Converter::Convert(extract_value->getType());
  const auto operand = Map(extract_value->getAggregateOperand(), local_var_map);

  vector<size_t> indices;
  for (auto idx : extract_value->indices()) {
    indices.emplace_back(idx);
  }

  return new ExtractValueExpr(type, operand, indices);
}

InsertValueExpr* InstrTranslator::Translate(
    const llvm::InsertValueInst* insert_value,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;
  using namespace std;

  const auto aggregate =
      Map(insert_value->getAggregateOperand(), local_var_map);
  const auto inserted_value =
      Map(insert_value->getInsertedValueOperand(), local_var_map);

  vector<size_t> indices;
  for (auto idx : insert_value->indices()) {
    indices.emplace_back(idx);
  }

  return new InsertValueExpr(inserted_value, aggregate, indices);
}

Value* InstrTranslator::Map(
    const llvm::Value* operand,
    const absl::flat_hash_map<const llvm::Value*, Expr*>& local_var_map) const {
  using namespace llvm;

  if (const auto c = dyn_cast<llvm::Constant>(operand)) {
    return Converter::Convert(c, global_map_, function_map_);
  }
  return local_var_map.at(operand);
}

}  // namespace brick
