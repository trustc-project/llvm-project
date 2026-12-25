//
// Created by Xiao Guo on 2026/9/29.
//

#include "brick/ir_printer/function_printer.h"

#include <string>

#include "absl/strings/str_join.h"
#include "brick/ir/basic_block.h"
#include "brick/ir/exprs/decl_expr.h"
#include "brick/ir/function.h"
#include "brick/ir_printer/expr_printer.h"
#include "fmt/format.h"

namespace brick {

void FunctionPrinter::Print(const Function& f, std::ostream& os,
                            const unsigned indent) {
  FunctionPrinter printer(os, indent);
  f.Accept(printer);
}

void FunctionPrinter::Visit(const Function& f) {
  using namespace std;

  absl::flat_hash_map<const Expr*, const std::string> expr_labels;
  absl::flat_hash_map<const BasicBlock*, const std::string> bb_labels;

  os_ << string(indent_, ' ')
      << fmt::format(
             "{} {}({})", f.GetReturnType()->ToString(), f.GetName(),
             absl::StrJoin(
                 f.Parameters() |
                     views::transform([&expr_labels](const DeclExpr* param) {
                       auto label = fmt::format("#{}", expr_labels.size());
                       expr_labels.emplace(param, label);
                       return fmt::format("{} {}", param->GetType()->ToString(),
                                          label);
                     }),
                 ", "));

  if (f.IsDeclaration()) {
    os_ << ";\n";
    return;
  }

  for (auto bb : f) {
    bb_labels.emplace(bb, fmt::format("{}", bb_labels.size()));
    for (auto expr : bb->Exprs()) {
      expr_labels.emplace(expr, fmt::format("#{}", expr_labels.size()));
    }
  }

  os_ << " {\n";
  indent_ += 2;
  if (auto const entry = f.GetEntry(); entry.has_value())
    os_ << string(indent_, ' ')
        << fmt::format("Entry: {}\n", bb_labels.at(entry.value()));

  ExprPrinter expr_printer(expr_labels, bb_labels, os_);
  os_ << string(indent_, ' ') << "Basic Blocks {\n";
  indent_ += 2;
  for (auto const bb : f) {
    os_ << string(indent_, ' ') << bb_labels.at(bb) << ":\n";
    indent_ += 2;
    for (auto const expr : bb->Exprs()) {
      os_ << string(indent_, ' ');
      if (expr->GetKind() != Expr::Kind::kReturn &&
          expr->GetKind() != Expr::Kind::kCache) {
        os_ << fmt::format("{} {} = ", expr->GetType()->ToString(),
                           expr_labels.at(expr));
      }

      expr->Accept(expr_printer);
      os_ << endl;
    }
    indent_ -= 2;
  }
  indent_ -= 2;
  os_ << string(indent_, ' ') << "}\n";
  if (f.GetNumOfEdges() > 0) {
    os_ << string(indent_, ' ') << "Edges {\n";
    indent_ += 2;
    for (auto& [edge, cond] : f.Edges()) {
      os_ << string(indent_, ' ')
          << fmt::format("{} -> {}:\n", bb_labels.at(edge.source),
                         bb_labels.at(edge.target));
      indent_ += 2;
      if (!cond.empty()) {
        for (auto& cmp : cond) {
          os_ << string(indent_, ' ');
          cmp.Accept(expr_printer);
          os_ << "\n";
        }

      } else {
        os_ << string(indent_, ' ') << "true\n";
      }
      indent_ -= 2;
    }

    indent_ -= 2;
    os_ << string(indent_, ' ') << "}\n";
  }
  indent_ -= 2;
  os_ << string(indent_, ' ') << "}\n";
}

}  // namespace brick