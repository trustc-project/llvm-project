#ifndef DEADLOCK_LOCK_GRAPH_H
#define DEADLOCK_LOCK_GRAPH_H

#include "LockRepresentation.h"
#include "llvm/IR/Value.h"
#include "llvm/IR/Instructions.h"
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <vector>
#include <set>
#include <string>

namespace deadlock {

struct LockEdge {
  LockInfo From;
  LockInfo To;
  std::vector<const llvm::Instruction *> Traces;

  // Peahen-style edge context information
  // Thread ID: identifies which thread acquires the locks (0 = unknown/single-thread)
  unsigned ThreadID = 0;
  // Source lock acquisition instruction (where From lock is held)
  const llvm::Instruction *SourceInst = nullptr;
  // Destination lock acquisition instruction (where To lock is acquired)
  const llvm::Instruction *DestInst = nullptr;
  // Function where this edge was created
  const llvm::Function *ContextFunc = nullptr;

  LockEdge() = default;
  LockEdge(const LockInfo &F, const LockInfo &T,
           const llvm::Instruction *Trace = nullptr)
    : From(F), To(T) {
    if (Trace) Traces.push_back(Trace);
    DestInst = Trace;
  }
  LockEdge(const LockInfo &F, const LockInfo &T,
           const llvm::Instruction *Src, const llvm::Instruction *Dst,
           unsigned TID = 0, const llvm::Function *Ctx = nullptr)
    : From(F), To(T), ThreadID(TID), SourceInst(Src), DestInst(Dst),
      ContextFunc(Ctx) {
    if (Dst) Traces.push_back(Dst);
  }
};

// Optimization: a single flat adjacency representation.
// Outer map: From-lock -> (To-lock -> edges). Using unordered_map (O(1) avg
// lookup) with the pre-defined LockInfoHash. This replaces the previous
// dual storage (ContextAdjList + AdjList) which duplicated trace data and
// used O(log V) std::map lookups in hot paths (DFS cycle detection,
// hasEdge, isMustEdge).
using EdgeList = std::vector<LockEdge>;
using InnerAdj =
    std::unordered_map<LockInfo, EdgeList, LockInfoHash>;
using AdjacencyMap =
    std::unordered_map<LockInfo, InnerAdj, LockInfoHash>;

class LockGraph {
public:
  LockGraph() = default;

  void addEdge(const LockInfo &From, const LockInfo &To,
               const llvm::Instruction *Trace = nullptr);

  void addEdge(const LockEdge &Edge);

  // Peahen-style: add edge with full context information
  void addContextEdge(const LockInfo &From, const LockInfo &To,
                      const llvm::Instruction *SrcInst,
                      const llvm::Instruction *DstInst,
                      unsigned ThreadID = 0,
                      const llvm::Function *Ctx = nullptr);

  void removeSelfLoops();

  bool hasEdge(const LockInfo &From, const LockInfo &To) const;

  std::vector<LockEdge> getEdgesFrom(const LockInfo &Lock) const;

  std::vector<LockEdge> getAllEdges() const;

  const std::set<LockInfo> &getVertices() const { return Vertices; }

  // Optimization: const-reference accessor to the adjacency map for
  // efficient SCC traversal without per-vertex lookups.
  const AdjacencyMap &getAdjacency() const { return ContextAdjList; }

  size_t numVertices() const { return Vertices.size(); }
  size_t numEdges() const;

  LockGraph computeMustGraph() const;

  // Peahen-style: get all thread IDs involved in edges
  std::set<unsigned> getThreadIDs() const;

  // Peahen-style: get edges with context info for a specific thread
  std::vector<LockEdge> getEdgesForThread(unsigned ThreadID) const;

  std::string toString() const;

private:
  std::set<LockInfo> Vertices;
  // Single source of truth: stores full LockEdge objects (including Traces).
  // The previous redundant AdjList (map<From,map<To,vector<Instruction*>>>)
  // has been removed; trace info is derived on demand from LockEdge.Traces,
  // roughly halving the per-edge memory footprint.
  AdjacencyMap ContextAdjList;

  bool isMustEdge(const LockInfo &From, const LockInfo &To) const;
};

} // namespace deadlock

#endif
