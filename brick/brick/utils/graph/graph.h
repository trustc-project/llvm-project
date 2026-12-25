//
// Created by xiaoguo on 10/29/25.
//

#ifndef BRICK_UTILS_GRAPH_GRAPH_H_
#define BRICK_UTILS_GRAPH_GRAPH_H_

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"

namespace brick {

template <typename Node>
class Graph {
 public:
  [[nodiscard]] auto begin() const { return nodes_.begin(); }
  [[nodiscard]] auto end() const { return nodes_.end(); }

  [[nodiscard]] bool IsEmpty() const { return nodes_.empty(); }

  [[nodiscard]] bool HasNode(Node const& node) const {
    return nodes_.contains(node);
  }
  bool AddNode(Node const& node) { return nodes_.emplace(node).second; }

  void RemoveNode(Node const& node) {
    if (auto const pred_it = node_to_predecessors_.find(node);
        pred_it != node_to_predecessors_.end()) {
      for (auto const& pred : pred_it->second) {
        if (pred == node) {
          continue;
        }
        auto const it = node_to_successors_.find(pred);
        it->second.erase(node);
        if (it->second.empty()) {
          node_to_successors_.erase(it);
        }
      }
    }

    if (auto const succ_it = node_to_successors_.find(node);
        succ_it != node_to_successors_.end()) {
      for (auto const& succ : succ_it->second) {
        if (succ == node) {
          continue;
        }
        auto const it = node_to_predecessors_.find(succ);
        it->second.erase(node);
        if (it->second.empty()) {
          node_to_predecessors_.erase(it);
        }
      }
    }

    node_to_predecessors_.erase(node);
    node_to_successors_.erase(node);
    nodes_.erase(node);
  }

  [[nodiscard]] auto GetNumOfNodes() const { return nodes_.size(); }

  [[nodiscard]] bool HasEdge(Node const& source, Node const& target) const {
    if (auto const it = node_to_successors_.find(source);
        it != node_to_successors_.end()) {
      return it->second.contains(target);
    }
    return false;
  }

  [[nodiscard]] size_t GetNumOfEdges() const {
    size_t num_edges = 0;
    for (auto& [_, successors] : node_to_successors_)
      num_edges += successors.size();
    return num_edges;
  }

  bool AddEdge(Node const& source, Node const& target) {
    if (nodes_.contains(source) && nodes_.contains(target)) {
      if (node_to_predecessors_[target].emplace(source).second) {
        node_to_successors_[source].emplace(target);
      }
      return true;
    }
    return false;
  }

  [[nodiscard]] const absl::flat_hash_set<Node>& GetPredecessors(
      Node const& node) const {
    static const absl::flat_hash_set<Node> kEmpty;
    return node_to_predecessors_.contains(node) ? node_to_predecessors_.at(node)
                                                : kEmpty;
  }

  [[nodiscard]] const absl::flat_hash_set<Node>& GetSuccessors(
      Node const& node) const {
    static const absl::flat_hash_set<Node> kEmpty;
    return node_to_successors_.contains(node) ? node_to_successors_.at(node)
                                              : kEmpty;
  }

 private:
  absl::flat_hash_set<Node> nodes_;
  absl::flat_hash_map<Node, absl::flat_hash_set<Node>> node_to_predecessors_,
      node_to_successors_;
};

}  // namespace brick

#endif  // BRICK_UTILS_GRAPH_GRAPH_H_
