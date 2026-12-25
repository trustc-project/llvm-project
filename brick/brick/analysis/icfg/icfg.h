//
// Created by xiaoguo on 11/21/25.
//

#ifndef BRICK_ANALYSIS_ICFG_ICFG_H_
#define BRICK_ANALYSIS_ICFG_ICFG_H_

#include "brick/ir/basic_block.h"
#include "brick/ir/exprs/cmp_expr.h"
#include "brick/utils/graph/edge.h"
#include "brick/utils/graph/graph.h"

namespace brick {

class BasicBlock;
class Function;
class GlobalVariable;
class Program;

struct IcfgEdge : Edge<const BasicBlock*> {
  enum {
    kNormal,
    kCall,
    kReturn,
  } kind;
  const BasicBlock* call_site;
  std::vector<CmpExpr> condition;
};

class ICFG {
 public:
  explicit ICFG(const absl::flat_hash_set<const GlobalVariable*>& globals_ref)
      : globals_ref_(globals_ref) {}
  ~ICFG();

  [[nodiscard]] auto begin() const { return graph_.begin(); }
  [[nodiscard]] auto end() const { return graph_.end(); }

  auto begin() { return basic_blocks_.begin(); }
  auto end() { return basic_blocks_.end(); }

  bool SetEntry(BasicBlock* const bb) {
    if (graph_.HasNode(bb)) {
      entry_ = bb;
      return true;
    }
    return false;
  }

  [[nodiscard]] std::optional<const BasicBlock*> GetEntry() const {
    return entry_ ? std::optional(entry_) : std::nullopt;
  }
  [[nodiscard]] std::optional<BasicBlock*> GetEntry() {
    return entry_ ? std::optional(entry_) : std::nullopt;
  }

  bool AddBasicBlock(BasicBlock* const basic_block) {
    if (graph_.AddNode(basic_block)) {
      basic_block->SetParent(nullptr);
      basic_blocks_.emplace(basic_block);
      return true;
    }
    return false;
  }

  // This function don't check if the 'basic_block' is still in use. Be careful!
  // void RemoveBasicBlock(BasicBlock* const basic_block) {
  //   for (const auto succ : graph_.GetSuccessors(basic_block)) {
  //     edges_.erase({.source = basic_block, .target = succ});
  //   }
  //   graph_.RemoveNode(basic_block);
  //   basic_blocks_.erase(basic_block);
  //   if (entry_ == basic_block) {
  //     entry_ = nullptr;
  //   }
  // }

  bool AddNormalEdge(const BasicBlock* source, const BasicBlock* target,
                     const std::vector<CmpExpr>& cond = {}) {
    return AddEdge({Edge{.source = source, .target = target}, IcfgEdge::kNormal,
                    nullptr, cond});
  }

  bool AddReturnEdge(const BasicBlock* source, const BasicBlock* target,
                     const BasicBlock* call_site) {
    return AddEdge({Edge{.source = source, .target = target},
                    IcfgEdge::kReturn,
                    call_site,
                    {}});
  }

  bool AddCallEdge(const BasicBlock* source, const BasicBlock* target) {
    return AddEdge({Edge{.source = source, .target = target},
                    IcfgEdge::kCall,
                    nullptr,
                    {}});
  }

  [[nodiscard]] auto Predecessors(const BasicBlock* bb) const {
    return graph_.GetPredecessors(bb) | std::views::all;
  }

  [[nodiscard]] auto Predecessors(const BasicBlock* bb) {
    return graph_.GetPredecessors(bb) |
           std::views::transform([](const BasicBlock* pred) {
             return const_cast<BasicBlock*>(pred);
           });
  }

  [[nodiscard]] auto Successors(const BasicBlock* bb) const {
    return graph_.GetSuccessors(bb) | std::views::all;
  }

  [[nodiscard]] auto Successors(const BasicBlock* bb) {
    return graph_.GetSuccessors(bb) |
           std::views::transform([](const BasicBlock* succ) {
             return const_cast<BasicBlock*>(succ);
           });
  }

  [[nodiscard]] std::optional<IcfgEdge> GetEdge(
      const BasicBlock* source, const BasicBlock* target) const {
    if (auto const it = edges_.find({.source = source, .target = target});
        it != edges_.end()) {
      return it->second;
    }
    return std::nullopt;
  }

  [[nodiscard]] auto GetNumOfEdges() const { return edges_.size(); }

  [[nodiscard]] bool IsEmpty() const { return graph_.IsEmpty(); }

  [[nodiscard]] auto Edges() const { return edges_ | std::views::values; }

  [[nodiscard]] const Graph<const BasicBlock*>& GetAsGraph() const {
    return graph_;
  }

  [[nodiscard]] auto GetNumOfGlobals() const { return globals_ref_.size(); }
  [[nodiscard]] auto Globals() const { return globals_ref_ | std::views::all; }

  [[nodiscard]] std::optional<const Expr*> GetSrcOf(const Expr* expr) const {
    const auto it = expr_src_map_.find(expr);
    return it != expr_src_map_.end() ? std::optional(it->second) : std::nullopt;
  }
  void SetSrc(const Expr* expr, const Expr* src) { expr_src_map_[expr] = src; }

 private:
  bool AddEdge(const IcfgEdge& edge) {
    if (graph_.AddEdge(edge.source, edge.target))
      return edges_
          .try_emplace({.source = edge.source, .target = edge.target}, edge)
          .second;
    return false;
  }

  // Do not free the elements of 'globals_ref_'
  absl::flat_hash_set<const GlobalVariable*> globals_ref_;
  BasicBlock* entry_ = nullptr;
  absl::flat_hash_set<BasicBlock*> basic_blocks_;
  absl::flat_hash_map<Edge<const BasicBlock*>, IcfgEdge,
                      EdgeHash<const BasicBlock*>>
      edges_;
  Graph<const BasicBlock*> graph_;

  absl::flat_hash_map<const Expr*, const Expr*> expr_src_map_;
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ICFG_ICFG_H_
