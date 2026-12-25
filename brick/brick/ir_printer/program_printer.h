//
// Created by Xiao Guo on 2026/9/29.
//

#ifndef BRICK_IR_PRINTER_PROGRAM_PRINTER_H_
#define BRICK_IR_PRINTER_PROGRAM_PRINTER_H_

#include <iostream>

#include "brick/ir/ir_visitor.h"

namespace brick {

class ProgramPrinter : public IrVisitor {
 public:
  static void Print(const Program&, std::ostream& os = std::cout,
                    unsigned indent = 0);
  explicit ProgramPrinter(std::ostream& os = std::cout,
                          const unsigned indent = 0)
      : os_(os), indent_(indent) {}
  void Visit(const Program&) override;

 private:
  std::ostream& os_;
  unsigned indent_;
};

}  // namespace brick

#endif  // BRICK_IR_PRINTER_PROGRAM_PRINTER_H_
