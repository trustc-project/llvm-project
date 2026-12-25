//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_IR_PROGRAM_H_
#define BRICK_IR_PROGRAM_H_

#include <ranges>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "brick/ir/metadata.h"

namespace brick {

class Function;
class GlobalVariable;
class IrVisitor;

class Program {
 public:
  Program(const absl::flat_hash_set<GlobalVariable *> &,
          const absl::flat_hash_set<Function *> &, Metadata);
  ~Program();

  [[nodiscard]] auto GetNumOfGlobals() const { return globals_.size(); }
  [[nodiscard]] auto Globals() const {
    return globals_ |
           std::views::transform([](const GlobalVariable *gv) { return gv; });
  }
  [[nodiscard]] auto Globals() { return globals_ | std::views::all; }

  [[nodiscard]] std::optional<const GlobalVariable *> GetGlobalVariable(
      const std::string_view name) const {
    auto const it = name_to_global_.find(name);
    return it != name_to_global_.end() ? std::optional(it->second)
                                       : std::nullopt;
  }
  [[nodiscard]] std::optional<GlobalVariable *> GetGlobalVariable(
      const std::string_view name) {
    auto const it = name_to_global_.find(name);
    return it != name_to_global_.end() ? std::optional(it->second)
                                       : std::nullopt;
  }

  [[nodiscard]] auto GetNumOfFunctions() const { return functions_.size(); }
  [[nodiscard]] std::optional<const Function *> GetFunction(
      const std::string_view name) const {
    auto const it = name_to_fn_.find(name);
    return it != name_to_fn_.end() ? std::optional(it->second) : std::nullopt;
  }
  [[nodiscard]] std::optional<Function *> GetFunction(
      const std::string_view name) {
    auto const it = name_to_fn_.find(name);
    return it != name_to_fn_.end() ? std::optional(it->second) : std::nullopt;
  }
  [[nodiscard]] auto Functions() const {
    return functions_ |
           std::views::transform([](const Function *fn) { return fn; });
  }
  [[nodiscard]] auto Functions() { return functions_ | std::views::all; }

  [[nodiscard]] const Metadata &GetMetadata() const { return metadata_; }
  [[nodiscard]] Metadata &GetMetadata() { return metadata_; }

  void Accept(IrVisitor &visitor) const;

 private:
  absl::flat_hash_set<GlobalVariable *> globals_;
  absl::flat_hash_map<std::string, GlobalVariable *> name_to_global_;

  absl::flat_hash_set<Function *> functions_;
  absl::flat_hash_map<std::string, Function *> name_to_fn_;

  Metadata metadata_;
};

}  // namespace brick

#endif  // BRICK_IR_PROGRAM_H_
