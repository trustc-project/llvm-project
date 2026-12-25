//
// Created by xiao on 5/8/26.
//

#ifndef BRICK_IR_METADATA_H_
#define BRICK_IR_METADATA_H_

#include <optional>
#include <string>
#include <string_view>

#include "absl/container/flat_hash_map.h"

namespace brick {

class Expr;
class Function;

class Metadata {
 public:
  void SetName(const Expr* expr, const std::string_view name) {
    expr_to_name_.insert_or_assign(expr, name);
  }
  [[nodiscard]] std::optional<std::string_view> GetName(
      const Expr* expr) const {
    if (const auto it = expr_to_name_.find(expr); it != expr_to_name_.end())
      return it->second;
    return std::nullopt;
  }

  void SetLine(const Expr* expr, const unsigned line) {
    expr_to_line_.insert_or_assign(expr, line);
  }
  [[nodiscard]] std::optional<unsigned> GetLine(const Expr* expr) const {
    if (const auto it = expr_to_line_.find(expr); it != expr_to_line_.end())
      return it->second;
    return std::nullopt;
  }

  void SetFileName(const Function* fn, const std::string_view filename) {
    fn_to_filename_.insert_or_assign(fn, filename);
  }
  [[nodiscard]] std::optional<std::string_view> GetFileName(
      const Function* fn) const {
    if (const auto it = fn_to_filename_.find(fn); it != fn_to_filename_.end())
      return it->second;
    return std::nullopt;
  }

  void Merge(const Metadata& other, const bool overwrite = false) {
    if (overwrite) {
      for (const auto& [expr, name] : other.expr_to_name_) {
        expr_to_name_.insert_or_assign(expr, name);
      }

      for (const auto [expr, line] : other.expr_to_line_) {
        expr_to_line_.insert_or_assign(expr, line);
      }
      for (const auto& [fn, filename] : other.fn_to_filename_) {
        fn_to_filename_.insert_or_assign(fn, filename);
      }

    } else {
      expr_to_name_.insert(expr_to_name_.begin(), expr_to_name_.end());
      expr_to_line_.insert(expr_to_line_.begin(), expr_to_line_.end());
      fn_to_filename_.insert(fn_to_filename_.begin(), fn_to_filename_.end());
    }
  }

  void Clear() {
    expr_to_name_.clear();
    expr_to_line_.clear();
    fn_to_filename_.clear();
  }

 private:
  absl::flat_hash_map<const Expr*, std::string> expr_to_name_;
  absl::flat_hash_map<const Expr*, unsigned> expr_to_line_;
  absl::flat_hash_map<const Function*, std::string> fn_to_filename_;
};

}  // namespace brick

#endif  // BRICK_IR_METADATA_H_
