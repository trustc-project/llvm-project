//
// Created by Xiao Guo on 2026/9/29.
//

#include "brick/ir_printer/program_printer.h"

#include "brick/ir/function.h"
#include "brick/ir/global_variable.h"
#include "brick/ir/program.h"
#include "brick/ir_printer/function_printer.h"

namespace brick {

void ProgramPrinter::Print(const Program& program, std::ostream& os,
                           const unsigned indent) {
  ProgramPrinter printer(os, indent);
  program.Accept(printer);
}
void ProgramPrinter::Visit(const Program& program) {
  using namespace std;
  for (auto const gv : program.Globals()) {
    os_ << string(indent_, ' ') << gv->ToString() << "\n";
  }

  FunctionPrinter printer(os_, indent_);
  for (auto const fn : program.Functions()) {
    fn->Accept(printer);
  }
}

}  // namespace brick