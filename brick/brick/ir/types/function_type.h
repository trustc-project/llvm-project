//
// Created by xiaoguo on 11/1/25.
//

#ifndef BRICK_IR_TYPES_FUNCTION_TYPE_H_
#define BRICK_IR_TYPES_FUNCTION_TYPE_H_

#include <optional>
#include <ranges>
#include <vector>

#include "brick/ir/type.h"

namespace brick {

class FunctionType final : public Type {
 public:
  FunctionType(const Type* ret_type,
               const std::vector<const Type*>& param_types)
      : ret_type_(ret_type), param_types_(param_types) {}

  [[nodiscard]] static const FunctionType* Get(const Type*,
                                               const std::vector<const Type*>&);

  [[nodiscard]] std::string ToString() const override;
  [[nodiscard]] const Type* GetReturnType() const { return ret_type_; }
  [[nodiscard]] auto GetNumOfParams() const { return param_types_.size(); }
  [[nodiscard]] auto ParamTypes() const {
    return param_types_ | std::views::all;
  }
  [[nodiscard]] std::optional<const Type*> GetParamType(
      const size_t idx) const {
    return idx < param_types_.size() ? std::optional(param_types_[idx])
                                     : std::nullopt;
  }

  [[nodiscard]] bool Equals(const Type& other) const override;
  [[nodiscard]] bool Equals(const FunctionType& other) const;
  [[nodiscard]] Kind GetKind() const override { return Kind::kFunction; }

 private:
  const Type* ret_type_;
  std::vector<const Type*> param_types_;
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_FUNCTION_TYPE_H_
