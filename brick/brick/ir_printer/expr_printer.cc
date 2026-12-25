//
// Created by Xiao Guo on 2026/10/1.
//

#include "brick/ir_printer/expr_printer.h"

#include "absl/strings/str_join.h"
#include "brick/ir/exprs.h"
#include "brick/ir/exprs/call_expr.h"
#include "brick/ir/function.h"
#include "fmt/format.h"

namespace brick {

std::string ExprPrinter::OperandToStr(const Value* operand) {
  if (auto const constant = dynamic_cast<const Constant*>(operand))
    return constant->ToString();
  if (auto const expr = dynamic_cast<const Expr*>(operand)) {
    auto const it = expr_labels_.find(expr);
    return it != expr_labels_.end() ? it->second : "undefined";
  }
  return "undefined";
}

void ExprPrinter::Visit(const AllocaExpr& alloca) {
  os_ << fmt::format("alloca {} x {}", alloca.GetAllocatedType()->ToString(),
                     OperandToStr(alloca.GetSize()));
}
void ExprPrinter::Visit(const ArithExpr& arith) {
  using namespace std;
  static const absl::flat_hash_map<ArithExpr::Opcode, const string_view>
      kOpcodeStrMap = {{ArithExpr::kAdd, "add"},   {ArithExpr::kSub, "sub"},
                       {ArithExpr::kMul, "mul"},   {ArithExpr::kSDiv, "sdiv"},
                       {ArithExpr::kUDiv, "udiv"}, {ArithExpr::kSRem, "srem"},
                       {ArithExpr::kURem, "urem"}, {ArithExpr::kFAdd, "fadd"},
                       {ArithExpr::kFSub, "fsub"}, {ArithExpr::kFMul, "fmul"},
                       {ArithExpr::kFDiv, "fdiv"}, {ArithExpr::kFRem, "frem"},
                       {ArithExpr::kShl, "shl"},   {ArithExpr::kLShr, "lshr"},
                       {ArithExpr::kAShr, "ashr"}, {ArithExpr::kAnd, "and"},
                       {ArithExpr::kOr, "or"},     {ArithExpr::kXor, "xor"}};

  os_ << fmt::format("{} {} {}", OperandToStr(arith.GetLhs()),
                     kOpcodeStrMap.at(arith.GetOpcode()),
                     OperandToStr(arith.GetRhs()));
}
void ExprPrinter::Visit(const CallExpr& call) {
  using namespace std;
  os_ << call.GetCallee()->GetName() << "(";
  os_ << absl::StrJoin(
      call.Args() | std::views::transform([this](const Value* operand) {
        return OperandToStr(operand);
      }),
      ", ");
  os_ << ")";
}
void ExprPrinter::Visit(const CastExpr& cast) {
  static const absl::flat_hash_map<CastKind, const std::string_view>
      kCastKindStrMap = {{kTrunc, "trunc"},       {kZExt, "zext"},
                         {kSExt, "sext"},         {kFPToUI, "fptoui"},
                         {kFPToSI, "ftosi"},      {kUIToFP, "uitofp"},
                         {kSIToFP, "sitofp"},     {kFPTrunc, "fptrunc"},
                         {kFPExt, "fpext"},       {kBitCast, "bitcast"},
                         {kPtrToInt, "ptrtoint"}, {kIntToPtr, "inttoptr"}};

  os_ << fmt::format("{} {}", kCastKindStrMap.at(cast.GetCastKind()),
                     OperandToStr(cast.GetSource()));
}
void ExprPrinter::Visit(const CmpExpr& cmp) {
  static const absl::flat_hash_map<CmpExpr::Predicate, const std::string_view>
      kPredStrMap = {{CmpExpr::kICmpEq, "eq"},    {CmpExpr::kICmpNe, "ne"},
                     {CmpExpr::kICmpUGe, "uge"},  {CmpExpr::kICmpUGt, "ugt"},
                     {CmpExpr::kICmpULe, "ule"},  {CmpExpr::kICmpULt, "ult"},
                     {CmpExpr::kICmpSGe, "sge"},  {CmpExpr::kICmpSGt, "sgt"},
                     {CmpExpr::kICmpSLt, "slt"},  {CmpExpr::kICmpSLe, "sle"},
                     {CmpExpr::kFCmpOEq, "foeq"}, {CmpExpr::kFCmpONe, "fone"},
                     {CmpExpr::kFCmpOGt, "fogt"}, {CmpExpr::kFCmpOLe, "fole"},
                     {CmpExpr::kFCmpOGe, "foge"}, {CmpExpr::kFCmpOLt, "folt"},
                     {CmpExpr::kFCmpUEq, "fueq"}, {CmpExpr::kFCmpUNe, "fune"},
                     {CmpExpr::kFCmpUGt, "fugt"}, {CmpExpr::kFCmpULe, "fule"},
                     {CmpExpr::kFCmpUGe, "fuge"}, {CmpExpr::kFCmpULt, "fult"}};

  os_ << fmt::format("{} {} {}", OperandToStr(cmp.GetLhs()),
                     kPredStrMap.at(cmp.GetPredicate()),
                     OperandToStr(cmp.GetRhs()));
}
void ExprPrinter::Visit(const DeclExpr& decl) {
  os_ << "decl " << decl.GetType()->ToString();
}
void ExprPrinter::Visit(const ExtractValueExpr& extract_value) {
  using namespace std;
  os_ << fmt::format("extract-value {}[",
                     OperandToStr(extract_value.GetOperand()));
  os_ << absl::StrJoin(extract_value.Indices(), "][");
  os_ << "]";
}
void ExprPrinter::Visit(const GetElemPtrExpr& get_elem_ptr) {
  using namespace std;

  os_ << "get-element-ptr " << OperandToStr(get_elem_ptr.GetPointer()) << "[";

  os_ << absl::StrJoin(get_elem_ptr.Indices() |
                           std::views::transform([this](const Value* operand) {
                             return OperandToStr(operand);
                           }),
                       "][");
  os_ << "]";
}
void ExprPrinter::Visit(const InsertValueExpr& insert_value) {
  using namespace std;
  os_ << fmt::format("insert-value {} to {}[",
                     OperandToStr(insert_value.GetInsertedValue()),
                     OperandToStr(insert_value.GetAggregateOperand()));
  os_ << absl::StrJoin(insert_value.Indices(), "][");
  os_ << "]";
}
void ExprPrinter::Visit(const LoadExpr& load) {
  os_ << fmt::format("load {}", OperandToStr(load.GetPointer()));
}
void ExprPrinter::Visit(const PhiExpr& phi) {
  using namespace std;
  os_ << "phi";
  for (auto [bb, value] : phi.IncomingValues()) {
    os_ << fmt::format(
        " [ {}, {} ]",
        bb_labels_.contains(bb) ? bb_labels_.at(bb) : "undefined",
        OperandToStr(value));
  }
}
void ExprPrinter::Visit(const SelectExpr& select) {
  os_ << fmt::format("if {} then {} else {}",
                     OperandToStr(select.GetCondition()),
                     OperandToStr(select.GetTrueValue()),
                     OperandToStr(select.GetFalseValue()));
}
void ExprPrinter::Visit(const StoreExpr& store) {
  os_ << fmt::format("store {} to {}", OperandToStr(store.GetValue()),
                     OperandToStr(store.GetPointer()));
}
void ExprPrinter::Visit(const ReturnExpr& ret) {
  using namespace std;
  os_ << "ret";
  if (auto const ret_val = ret.GetReturnValue(); ret_val.has_value()) {
    os_ << " " << OperandToStr(ret_val.value());
  }
}

void ExprPrinter::Visit(const CacheExpr& cache) {
  os_ << fmt::format("cache {}", OperandToStr(cache.GetCachedValue()));
}
void ExprPrinter::Visit(const ReadCacheExpr&) { os_ << "read-cache"; }

}  // namespace brick