//
// Created by Xiao Guo on 2026/10/21.
//

#ifndef BRICK_UTILS_GRAPH_DOMINATOR_TREE_H_
#define BRICK_UTILS_GRAPH_DOMINATOR_TREE_H_

#include <list>

#include "brick/utils/graph/graph.h"

namespace brick {

template <typename Node>
class DominatorTree {
 public:
  using NodeSet = absl::flat_hash_set<Node>;
  using NodeMap = absl::flat_hash_map<Node, Node>;
  DominatorTree(const Graph<Node>& graph, Node const& entry) {
    if (!graph.HasNode(entry)) {
      throw std::invalid_argument("Entry node does not exist in graph");
    }

    // 1. Find all nodes reachable from entry.
    std::list<Node> worklist{entry};
    reachable_nodes_.emplace(entry);

    while (!worklist.empty()) {
      Node node = worklist.front();
      worklist.pop_front();

      for (auto const& succ : graph.GetSuccessors(node)) {
        if (reachable_nodes_.emplace(succ).second) {
          worklist.emplace_back(succ);
        }
      }
    }

    // 2. Initialize dominator sets.
    absl::flat_hash_map<Node, NodeSet> dominators;

    for (auto const& node : reachable_nodes_) {
      if (node == entry) {
        dominators.emplace(node, NodeSet{node});
      } else {
        dominators.emplace(node, reachable_nodes_);
      }
    }

    // 3. Iteratively compute dominator sets until convergence.
    bool changed;
    do {
      changed = false;

      for (auto const& node : reachable_nodes_) {
        if (node == entry) {
          continue;
        }

        NodeSet new_dominators = reachable_nodes_;
        bool has_predecessor = false;

        for (auto const& pred : graph.GetPredecessors(node)) {
          if (!reachable_nodes_.contains(pred)) {
            continue;
          }

          has_predecessor = true;
          auto const& pred_dominators = dominators.at(pred);

          for (auto it = new_dominators.begin(); it != new_dominators.end();) {
            if (!pred_dominators.contains(*it)) {
              new_dominators.erase(it++);
            } else {
              ++it;
            }
          }
        }

        // Every reachable non-entry node has a reachable predecessor.
        if (!has_predecessor) {
          throw std::logic_error(
              "Reachable non-entry node has no reachable predecessor");
        }

        new_dominators.emplace(node);

        if (new_dominators != dominators.at(node)) {
          dominators.at(node) = std::move(new_dominators);
          changed = true;
        }
      }
    } while (changed);

    // 4. Compute immediate dominators and build the tree.
    for (auto const& node : reachable_nodes_) {
      if (node == entry) {
        continue;
      }

      std::optional<Node> idom;

      for (auto const& candidate : dominators.at(node)) {
        if (candidate == node) {
          continue;
        }

        // The immediate dominator is the strict dominator with
        // the largest dominator set.
        if (!idom ||
            dominators.at(candidate).size() > dominators.at(*idom).size()) {
          idom = candidate;
        }
      }

      if (!idom) {
        throw std::logic_error("Failed to find immediate dominator");
      }

      immediate_dominator_.emplace(node, *idom);
      children_[*idom].emplace(node);
    }
  }
  [[nodiscard]] bool IsReachable(Node const& node) const {
    return reachable_nodes_.contains(node);
  }

  [[nodiscard]] NodeSet const& GetChildren(Node const& node) const {
    static const NodeSet kEmpty;
    auto it = children_.find(node);
    return it == children_.end() ? kEmpty : it->second;
  }

  [[nodiscard]] NodeSet const& GetReachableNodes() const {
    return reachable_nodes_;
  }

  [[nodiscard]] bool Dominates(Node const& dominator, Node const& node) const {
    if (!reachable_nodes_.contains(dominator) ||
        !reachable_nodes_.contains(node)) {
      return false;
    }

    Node current = node;

    while (true) {
      if (current == dominator) {
        return true;
      }

      auto it = immediate_dominator_.find(current);
      if (it == immediate_dominator_.end()) {
        // Reached the entry node without finding dominator.
        return false;
      }

      current = it->second;
    }
  }

 private:
  NodeSet reachable_nodes_;

  // node -> immediate dominator
  NodeMap immediate_dominator_;

  // node -> children in the dominator tree
  absl::flat_hash_map<Node, NodeSet> children_;
};

}  // namespace brick

#endif  // BRICK_UTILS_GRAPH_DOMINATOR_TREE_H_
