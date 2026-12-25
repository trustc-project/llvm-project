#ifndef DEADLOCK_THREAD_ANALYSIS_H
#define DEADLOCK_THREAD_ANALYSIS_H

#include "llvm/IR/Instructions.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Module.h"
#include <map>
#include <vector>
#include <set>

namespace deadlock {

struct ThreadInfo {
  const llvm::Function *EntryPoint;
  const llvm::Instruction *CreateSite;
  bool IsMain;

  ThreadInfo()
    : EntryPoint(nullptr), CreateSite(nullptr), IsMain(false) {}

  ThreadInfo(const llvm::Function *EP, const llvm::Instruction *CS,
             bool Main = false)
    : EntryPoint(EP), CreateSite(CS), IsMain(Main) {}

  bool operator==(const ThreadInfo &Other) const {
    return EntryPoint == Other.EntryPoint &&
           CreateSite == Other.CreateSite &&
           IsMain == Other.IsMain;
  }

  bool operator<(const ThreadInfo &Other) const {
    if (EntryPoint != Other.EntryPoint) return EntryPoint < Other.EntryPoint;
    if (CreateSite != Other.CreateSite) return CreateSite < Other.CreateSite;
    return IsMain < Other.IsMain;
  }

  std::string getName() const;
};

struct ThreadGraph {
  std::set<ThreadInfo> Threads;
  std::map<ThreadInfo, std::vector<ThreadInfo>> ThreadEdges;
  ThreadInfo MainThread;

  void addThread(const ThreadInfo &T);
  void addEdge(const ThreadInfo &Parent, const ThreadInfo &Child);
  bool hasThread(const ThreadInfo &T) const;
  std::vector<ThreadInfo> getChildren(const ThreadInfo &T) const;
  std::vector<ThreadInfo> getAllThreads() const;
  size_t size() const { return Threads.size(); }
};

class ThreadAnalysis {
public:
  explicit ThreadAnalysis(const llvm::Module &M);

  void run();

  const ThreadGraph &getThreadGraph() const { return TG; }

  std::vector<ThreadInfo> getThreadEntryPoints() const;

  // Returns the number of pthread_create calls that spawn the given function
  // as a thread entry point. If > 1, multiple concurrent instances of the same
  // function can run and potentially deadlock with each other.
  unsigned getThreadCreateCount(const llvm::Function *F) const;

  // Returns true if the function is a thread entry point that may have
  // multiple concurrently-running instances.
  bool mayHaveMultipleInstances(const llvm::Function *F) const;

  // Returns the set of all thread entry point functions discovered.
  const std::set<const llvm::Function *> &getThreadEntryFuncSet() const {
    return ThreadEntryFuncs;
  }

  void setVerbose(bool V) { Verbose = V; }

private:
  const llvm::Module &Mod;
  ThreadGraph TG;
  bool Verbose = false;

  // Tracks how many times each function is passed to pthread_create.
  // This is critical for deadlock detection: if f_thread is spawned twice,
  // two instances run concurrently and an AB-BA lock pattern within f_thread
  // is a real (not single-thread) deadlock.
  std::map<const llvm::Function *, unsigned> ThreadCreateCount;

  // Set of all thread entry-point functions (discovered via pthread_create).
  std::set<const llvm::Function *> ThreadEntryFuncs;

  void discoverThreads(const llvm::Function *F,
                        std::set<const llvm::Function *> &Visited);

  void analyzeCall(const llvm::Instruction *I,
                   const llvm::Function *Callee,
                   std::set<const llvm::Function *> &Visited);
};

} // namespace deadlock

#endif
