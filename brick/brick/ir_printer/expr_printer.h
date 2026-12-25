//
// Created by Xiao Guo on 2026/10/1.
//

#ifndef BRICK_IR_PRINTER_EXPR_PRINTER_H_
#define BRICK_IR_PRINTER_EXPR_PRINTER_H_

#include <iostream>

#include "absl/container/flat_hash_map.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

class Expr;
class Value;

class ExprPrinter : public IrVisitor {
 public:
  explicit ExprPrinter(
      const absl::flat_hash_map<const Expr*, const std::string>& expr_labels,
      const absl::flat_hash_map<const BasicBlock*, const std::string>&
          bb_labels,
      std::ostream& os = std::cout)
      : os_(os), expr_labels_(expr_labels), bb_labels_(bb_labels) {}
  void Visit(const AllocaExpr&) override;
  void Visit(const ArithExpr&) override;
  void Visit(const CallExpr&) override;
  void Visit(const CastExpr&) override;
  void Visit(const CmpExpr&) override;
  void Visit(const DeclExpr&) override;
  void Visit(const ExtractValueExpr&) override;
  void Visit(const GetElemPtrExpr&) override;
  void Visit(const InsertValueExpr&) override;
  void Visit(const LoadExpr&) override;
  void Visit(const PhiExpr&) override;
  void Visit(const SelectExpr&) override;
  void Visit(const StoreExpr&) override;
  void Visit(const ReturnExpr&) override;
  void Visit(const CacheExpr&) override;
  void Visit(const ReadCacheExpr&) override;

 private:
  std::string OperandToStr(const Value*);

  std::ostream& os_;
  absl::flat_hash_map<const Expr*, const std::string> expr_labels_;
  absl::flat_hash_map<const BasicBlock*, const std::string> bb_labels_;
};

}  // namespace brick

#endif  // BRICK_IR_PRINTER_EXPR_PRINTER_H_
