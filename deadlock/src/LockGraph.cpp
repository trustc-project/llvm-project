#include "LockGraph.h"
#include "Utils.h"
#include <algorithm>

namespace deadlock {

// Optimization: traces are now derived on demand from LockEdge.Traces stored
// in ContextAdjList, so the separate syncAdjList() / AdjList bookkeeping is gone.

// Optimization: edge deduplication. Previously, every call to addEdge or
// addContextEdge unconditionally pushed a new LockEdge onto the (From,To)
// edge-list. In functions with loops, the worklist reprocesses blocks many
// times and the same (From, To, DestInst, ThreadID) edge was re-added on
// every reprocessing, causing severe edge explosion (e.g. 258,333 edges for
// a 10-iteration loop in the eztrace benchmark). This made cycle detection
// effectively hang. Now we deduplicate by (DestInst, ThreadID) so that each
// unique acquisition site contributes at most one edge per (From, To) pair.
void LockGraph::addEdge(const LockInfo &From, const LockInfo &To,
                        const llvm::Instruction *Trace) {
  if (From == To) return;

  Vertices.insert(From);
  Vertices.insert(To);

  auto &EdgeVec = ContextAdjList[From][To];
  // Deduplicate by trace instruction
  for (const auto &E : EdgeVec) {
    if (E.DestInst == Trace) return;
  }

  LockEdge E(From, To, Trace);
  EdgeVec.push_back(E);
}

void LockGraph::addEdge(const LockEdge &Edge) {
  if (Edge.From == Edge.To) return;

  Vertices.insert(Edge.From);
  Vertices.insert(Edge.To);

  auto &EdgeVec = ContextAdjList[Edge.From][Edge.To];
  for (const auto &E : EdgeVec) {
    if (E.DestInst == Edge.DestInst && E.ThreadID == Edge.ThreadID) return;
  }

  EdgeVec.push_back(Edge);
}

void LockGraph::addContextEdge(const LockInfo &From, const LockInfo &To,
                                const llvm::Instruction *SrcInst,
                                const llvm::Instruction *DstInst,
                                unsigned ThreadID,
                                const llvm::Function *Ctx) {
  if (From == To) return;

  Vertices.insert(From);
  Vertices.insert(To);

  auto &EdgeVec = ContextAdjList[From][To];
  // Deduplicate: same destination instruction + same thread = same edge.
  for (const auto &E : EdgeVec) {
    if (E.DestInst == DstInst && E.ThreadID == ThreadID) return;
  }

  LockEdge E(From, To, SrcInst, DstInst, ThreadID, Ctx);
  EdgeVec.push_back(E);
}

void LockGraph::removeSelfLoops() {
  // Optimization: erase in place instead of rebuilding two whole maps.
  for (auto it = ContextAdjList.begin(); it != ContextAdjList.end();) {
    auto &ToMap = it->second;
    for (auto it2 = ToMap.begin(); it2 != ToMap.end();) {
      if (it2->first == it->first) {
        it2 = ToMap.erase(it2);
      } else {
        ++it2;
      }
    }
    if (ToMap.empty()) {
      it = ContextAdjList.erase(it);
    } else {
      ++it;
    }
  }
}

bool LockGraph::hasEdge(const LockInfo &From, const LockInfo &To) const {
  auto It = ContextAdjList.find(From);
  if (It == ContextAdjList.end()) return false;
  return It->second.find(To) != It->second.end();
}

std::vector<LockEdge> LockGraph::getEdgesFrom(const LockInfo &Lock) const {
  std::vector<LockEdge> Edges;
  auto It = ContextAdjList.find(Lock);
  if (It == ContextAdjList.end()) return Edges;

  for (const auto &[To, EdgeVec] : It->second) {
    for (const auto &E : EdgeVec) {
      Edges.push_back(E);
    }
  }
  return Edges;
}

std::vector<LockEdge> LockGraph::getAllEdges() const {
  std::vector<LockEdge> Edges;
  for (const auto &[From, ToMap] : ContextAdjList) {
    for (const auto &[To, EdgeVec] : ToMap) {
      for (const auto &E : EdgeVec) {
        Edges.push_back(E);
      }
    }
  }
  return Edges;
}

size_t LockGraph::numEdges() const {
  size_t Count = 0;
  for (const auto &[_, ToMap] : ContextAdjList) {
    for (const auto &[__, EdgeVec] : ToMap) {
      Count += EdgeVec.size();
    }
  }
  return Count;
}

bool LockGraph::isMustEdge(const LockInfo &From, const LockInfo &To) const {
  // Optimization: derive directly from ContextAdjList (no separate AdjList).
  auto It = ContextAdjList.find(From);
  if (It == ContextAdjList.end()) return false;
  auto It2 = It->second.find(To);
  if (It2 == It->second.end()) return false;
  for (const auto &E : It2->second) {
    if (!E.Traces.empty()) return true;
  }
  return false;
}

LockGraph LockGraph::computeMustGraph() const {
  LockGraph MustG;
  for (const auto &[From, ToMap] : ContextAdjList) {
    for (const auto &[To, EdgeVec] : ToMap) {
      for (const auto &E : EdgeVec) {
        if (!E.Traces.empty()) {
          MustG.addEdge(E);
        }
      }
    }
  }
  return MustG;
}

std::set<unsigned> LockGraph::getThreadIDs() const {
  std::set<unsigned> IDs;
  for (const auto &[From, ToMap] : ContextAdjList) {
    for (const auto &[To, EdgeVec] : ToMap) {
      for (const auto &E : EdgeVec) {
        IDs.insert(E.ThreadID);
      }
    }
  }
  return IDs;
}

std::vector<LockEdge> LockGraph::getEdgesForThread(unsigned ThreadID) const {
  std::vector<LockEdge> Edges;
  for (const auto &[From, ToMap] : ContextAdjList) {
    for (const auto &[To, EdgeVec] : ToMap) {
      for (const auto &E : EdgeVec) {
        if (E.ThreadID == ThreadID) {
          Edges.push_back(E);
        }
      }
    }
  }
  return Edges;
}

std::string LockGraph::toString() const {
  std::string Result;
  Result += "LockGraph {\n";
  Result += "  Vertices: " + std::to_string(Vertices.size()) + "\n";
  Result += "  Edges: " + std::to_string(numEdges()) + "\n";

  for (const auto &[From, ToMap] : ContextAdjList) {
    for (const auto &[To, EdgeVec] : ToMap) {
      for (const auto &E : EdgeVec) {
        Result += "    " + From.getName() + " -> " + To.getName();
        if (E.ThreadID > 0) {
          Result += " (T" + std::to_string(E.ThreadID) + ")";
        }
        if (E.Traces.size() > 1) {
          Result += " (" + std::to_string(E.Traces.size()) + " times)";
        }
        Result += "\n";
      }
    }
  }
  Result += "}\n";
  return Result;
}

} // namespace deadlock
