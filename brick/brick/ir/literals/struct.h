//
// Created by xiao on 4/15/26.
//

#ifndef BRICK_IR_LITERALS_STRUCT_H_
#define BRICK_IR_LITERALS_STRUCT_H_

#include <optional>
#include <vector>

#include "brick/ir/literal.h"
#include "brick/ir/types/struct_type.h"

namespace brick {

class Struct final : public Literal {
 public:
  explicit Struct(const std::vector<Constant*>&);
  static Struct* Get(const std::vector<Constant*>&);

  [[nodiscard]] std::string ToString() const override;
  [[nodiscard]] const StructType* GetType() const override {
    return static_cast<const StructType*>(Constant::GetType());  // NOLINT
  }

  [[nodiscard]] auto begin() const { return members_.begin(); }
  [[nodiscard]] auto end() const { return members_.end(); }
  [[nodiscard]] auto rbegin() const { return members_.rbegin(); }
  [[nodiscard]] auto rend() const { return members_.rend(); }

  [[nodiscard]] size_t GetNumOfMembers() const { return members_.size(); }

  [[nodiscard]] std::optional<const Constant*> GetMember(
      const size_t idx) const {
    return idx < members_.size() ? std::optional(members_[idx]) : std::nullopt;
  }

 private:
  std::vector<Constant*> members_;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_STRUCT_H_
