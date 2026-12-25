//
// Created by xiao on 12/8/25.
//

#include "brick/analysis/icfg/icfg_printer.h"

#include "brick/analysis/icfg/icfg.h"
#include "brick/ir/basic_block.h"
#include "brick/ir/global_variable.h"
#include "brick/ir_printer/expr_printer.h"
#include "fmt/format.h"

namespace brick {

void IcfgPrinter::Print(const ICFG& icfg, std::ostream& os, size_t indent) {
  using namespace std;
  using namespace absl;

  if (icfg.GetNumOfGlobals() > 0) {
    os << string(indent, ' ') << "Globals {\n";
    indent += 2;
    for (auto const var : icfg.Globals()) {
      os << string(indent, ' ') << var->ToString() << "\n";
    }
    indent -= 2;
    os << string(indent, ' ') << "}\n";
  }

  flat_hash_map<const Expr*, const string> expr_labels;
  flat_hash_map<const BasicBlock*, const string> bb_labels;

  for (auto const bb : icfg) {
    bb_labels.try_emplace(bb, fmt::format("{}", bb_labels.size()));
    for (auto expr : bb->Exprs()) {
      expr_labels.emplace(expr, fmt::format("#{}", expr_labels.size()));
    }
  }

  if (auto const entry = icfg.GetEntry(); entry.has_value())
    os << string(indent, ' ')
       << fmt::format("Entry: {}\n", bb_labels.at(entry.value()));

  ExprPrinter expr_printer(expr_labels, bb_labels, os);

  os << string(indent, ' ') << "Basic Blocks {\n";
  indent += 2;
  for (auto const bb : icfg) {
    os << string(indent, ' ') << bb_labels.at(bb) << ":\n";
    indent += 2;
    for (auto const expr : bb->Exprs()) {
      os << string(indent, ' ');
      if (expr->GetKind() != Expr::Kind::kCache) {
        os << fmt::format("{} {} = ", expr->GetType()->ToString(),
                          expr_labels.at(expr));
      }
      expr->Accept(expr_printer);
      os << endl;
    }
    indent -= 2;
  }
  indent -= 2;
  os << string(indent, ' ') << "}\n";

  if (icfg.GetNumOfEdges() > 0) {
    os << string(indent, ' ') << "Edges {\n";
    indent += 2;
    for (auto& edge : icfg.Edges()) {
      os << string(indent, ' ')
         << fmt::format("{} -> {}:\n", bb_labels.at(edge.source),
                        bb_labels.at(edge.target));

      indent += 2;
      switch (edge.kind) {
        case IcfgEdge::kNormal:
          if (!edge.condition.empty()) {
            for (auto& cmp : edge.condition) {
              os << string(indent, ' ');
              cmp.Accept(expr_printer);
              os << "\n";
            }

          } else {
            os << string(indent, ' ') << "true\n";
          }
          break;
        case IcfgEdge::kCall:
          os << string(indent, ' ') << "call\n";
          break;
        case IcfgEdge::kReturn:
          os << string(indent, ' ')
             << fmt::format("call site is {}\n", bb_labels.at(edge.call_site));
          break;
      }
      indent -= 2;
    }
    indent -= 2;
    os << string(indent, ' ') << "}\n";
  }
}

}  // namespace brick