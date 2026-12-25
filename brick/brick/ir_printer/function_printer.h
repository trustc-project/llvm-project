//
// Created by Xiao Guo on 2026/9/29.
//

#ifndef BRICK_IR_PRINTER_FUNCTION_PRINTER_H_
#define BRICK_IR_PRINTER_FUNCTION_PRINTER_H_

#include <iostream>

#include "absl/container/flat_hash_map.h"
#include "brick/ir/ir_visitor.h"

namespace brick {

class Expr;
class Value;

class FunctionPrinter : public IrVisitor {
 public:
  static void Print(const Function&, std::ostream& os = std::cout,
                    unsigned indent = 0);
  explicit FunctionPrinter(std::ostream& os = std::cout,
                           const unsigned indent = 0)
      : os_(os), indent_(indent) {}
  void Visit(const Function&) override;

 private:
  std::ostream& os_;
  unsigned indent_;
};

}  // namespace brick

#endif  // BRICK_IR_PRINTER_FUNCTION_PRINTER_H_
