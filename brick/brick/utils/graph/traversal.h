//
// Created by xiao on 12/17/25.
//

#ifndef BRICK_UTILS_GRAPH_TRAVERSAL_H_
#define BRICK_UTILS_GRAPH_TRAVERSAL_H_

#include <limits>

#include "brick/utils/graph/graph.h"

namespace brick::graph {

enum class TravAction { kContinue, kSkip, kStop };

template <typename Node>
class Traversal {
 public:
  class Visitor {
   public:
    virtual ~Visitor() = default;
    // 返回kContinue，kSkip或kStop
    virtual TravAction Discover(Node const&) = 0;
    // 返回kContinue，kSkip或kStop
    virtual TravAction Advance(Node const& source, Node const& target) = 0;
    // 返回kContinue或kStop
    virtual TravAction Reverse(Node const& source, Node const& target) = 0;
    // 返回kContinue或kStop
    virtual TravAction Finish(Node const&) = 0;
  };

  explicit Traversal(const Graph<Node>& graph) : graph_(graph) {}

  void DFS(Node const& start, Visitor& visitor,
           const unsigned bound = std::numeric_limits<unsigned>::max()) {
    if (0 == bound || !graph_.HasNode(start)) return;
    DfsImpl(start, visitor, bound);
  }

 private:
  // 返回kContinue或kStop
  TravAction DfsImpl(Node const& curr, Visitor& visitor, const unsigned bound) {
    if (0 == bound) return TravAction::kContinue;

    switch (visitor.Discover(curr)) {
      case TravAction::kSkip:
        return TravAction::kContinue;
      case TravAction::kStop:
        return TravAction::kStop;
      default:;
    }
    for (auto& s : graph_.GetSuccessors(curr)) {
      switch (visitor.Advance(curr, s)) {
        case TravAction::kSkip:
          continue;
        case TravAction::kStop:
          return TravAction::kStop;
        default:;
      }
      if (TravAction::kStop == DfsImpl(s, visitor, bound - 1)) {
        return TravAction::kStop;
      }
      if (TravAction::kStop == visitor.Reverse(curr, s)) {
        return TravAction::kStop;
      }
    }
    return TravAction::kStop == visitor.Finish(curr) ? TravAction::kStop
                                                     : TravAction::kContinue;
  }

  const Graph<Node>& graph_;
};

}  // namespace brick::graph

#endif  // BRICK_UTILS_GRAPH_TRAVERSAL_H_
