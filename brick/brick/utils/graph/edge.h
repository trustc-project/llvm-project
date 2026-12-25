//
// Created by xiaoguo on 10/29/25.
//

#ifndef BRICK_UTILS_GRAPH_EDGE_H_
#define BRICK_UTILS_GRAPH_EDGE_H_

namespace brick {

template <typename Node>
struct Edge {
  bool operator==(const Edge& other) const {
    return source == other.source && target == other.target;
  }
  Node source, target;
};

template <typename Node>
struct EdgeHash {
  std::size_t operator()(Edge<Node> const& edge) const {
    return std::hash<Node>{}(edge.source) * 31 + std::hash<Node>{}(edge.target);
  }
};

}  // namespace brick

#endif  // BRICK_UTILS_GRAPH_EDGE_H_
