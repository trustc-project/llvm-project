//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_FUNCTION_H_
#define BRICK_IR_FUNCTION_H_

#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "basic_block.h"
#include "brick/ir/constant.h"
#include "brick/ir/exprs/cmp_expr.h"
#include "brick/ir/types/function_type.h"
#include "brick/ir/types/pointer_type.h"
#include "brick/utils/graph/edge.h"
#include "brick/utils/graph/graph.h"

namespace brick {

class BasicBlock;
class DeclExpr;
class IrVisitor;

class Function final : public Constant {
 public:
  Function(const Type*, std::string, const std::vector<DeclExpr*>& = {});
  ~Function() override;
  [[nodiscard]] const PointerType* GetType() const override {
    return static_cast<const PointerType*>(Constant::GetType());  // NOLINT
  }

  [[nodiscard]] const FunctionType* GetFunctionType() const {
    return static_cast<const FunctionType*>(  // NOLINT
        GetType()->GetPointeeType());
  }
  [[nodiscard]] const Type* GetReturnType() const {
    return GetFunctionType()->GetReturnType();
  }

  [[nodiscard]] auto Parameters() const {
    return parameters_ |
           std::views::transform([](const DeclExpr* param) { return param; });
  }
  [[nodiscard]] auto Parameters() { return parameters_ | std::views::all; }

  [[nodiscard]] std::string ToString() const override { return name_; }

  [[nodiscard]] std::string_view GetName() const { return name_; }

  [[nodiscard]] size_t GetNumOfParams() const { return parameters_.size(); }

  [[nodiscard]] std::optional<const DeclExpr*> GetParameter(
      const size_t idx) const {
    return idx < parameters_.size() ? std::optional(parameters_[idx])
                                    : std::nullopt;
  }
  [[nodiscard]] std::optional<DeclExpr*> GetParameter(const size_t idx) {
    return idx < parameters_.size() ? std::optional(parameters_[idx])
                                    : std::nullopt;
  }

  [[nodiscard]] bool IsDeclaration() const { return basic_blocks_.empty(); }

  [[nodiscard]] auto begin() const { return graph_.begin(); }
  [[nodiscard]] auto end() const { return graph_.end(); }

  [[nodiscard]] auto begin() { return basic_blocks_.cbegin(); }
  [[nodiscard]] auto end() { return basic_blocks_.cend(); }

  [[nodiscard]] auto Edges() const {
    using namespace std;
    return edges_ | views::all;
  }

  bool AddBasicBlock(BasicBlock* const bb) {
    if (graph_.AddNode(bb)) {
      bb->SetParent(this);
      basic_blocks_.emplace_back(bb);
      return true;
    }
    return false;
  }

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

  [[nodiscard]] auto Predecessors(const BasicBlock* bb) {
    return graph_.GetPredecessors(bb) |
           std::views::transform([](const BasicBlock* pred) {
             return const_cast<BasicBlock*>(pred);
           });
  }

  [[nodiscard]] auto Predecessors(const BasicBlock* bb) const {
    return graph_.GetPredecessors(bb) | std::views::all;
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

  [[nodiscard]] auto GetNumOfEdges() const { return edges_.size(); }

  [[nodiscard]] bool HasEdge(const BasicBlock* source,
                             const BasicBlock* target) const {
    return edges_.contains({.source = source, .target = target});
  }
  template <typename ExprType>
  [[nodiscard]] std::vector<ExprType*> Collect() {
    std::vector<ExprType*> result;
    for (const auto bb : basic_blocks_) {
      for (const auto expr : bb->Exprs()) {
        if (auto target = dynamic_cast<ExprType*>(expr)) {
          result.emplace_back(target);
        }
      }
    }
    return result;
  }

  template <typename ExprType>
  [[nodiscard]] std::vector<const ExprType*> Collect() const {
    std::vector<const ExprType*> result;
    for (const auto bb : basic_blocks_) {
      for (const auto expr : bb->Exprs()) {
        if (auto target = dynamic_cast<const ExprType*>(expr)) {
          result.emplace_back(target);
        }
      }
    }
    return result;
  }

  [[nodiscard]] std::optional<std::vector<CmpExpr>> GetCondition(
      const BasicBlock* source, const BasicBlock* target) {
    const auto it = edges_.find({.source = source, .target = target});
    return it != edges_.end() ? std::optional(it->second) : std::nullopt;
  }

  bool AddEdge(const BasicBlock* source, const BasicBlock* target,
               const std::vector<CmpExpr>& cond = {}) {
    if (graph_.AddEdge(source, target))
      return edges_.try_emplace({.source = source, .target = target}, cond)
          .second;
    return false;
  }

  void Accept(IrVisitor& visitor) const;

  [[nodiscard]] const Graph<const BasicBlock*>& GetAsGraph() const {
    return graph_;
  }

 private:
  std::string name_;
  std::vector<DeclExpr*> parameters_;

  BasicBlock* entry_ = nullptr;
  std::vector<BasicBlock*> basic_blocks_;
  absl::flat_hash_map<Edge<const BasicBlock*>, std::vector<CmpExpr>,
                      EdgeHash<const BasicBlock*>>
      edges_;
  Graph<const BasicBlock*> graph_;
};

}  // namespace brick

#endif  // BRICK_IR_FUNCTION_H_
