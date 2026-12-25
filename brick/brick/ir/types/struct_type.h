//
// Created by xiaoguo on 11/21/25.
//

#ifndef BRICK_IR_TYPES_STRUCT_TYPE_H_
#define BRICK_IR_TYPES_STRUCT_TYPE_H_

#include <optional>
#include <vector>

#include "brick/ir/type.h"

namespace brick {

class StructType final : public Type {
 public:
  explicit StructType(const std::vector<const Type*>& member_types)
      : member_types_(member_types) {}

  [[nodiscard]] Kind GetKind() const override { return Kind::kStruct; }

  [[nodiscard]] static const StructType* Get(const std::vector<const Type*>&);

  [[nodiscard]] auto begin() const { return member_types_.begin(); }
  [[nodiscard]] auto end() const { return member_types_.end(); }

  [[nodiscard]] auto rbegin() const { return member_types_.rbegin(); }
  [[nodiscard]] auto rend() const { return member_types_.rend(); }

  [[nodiscard]] std::optional<const Type*> GetMemberType(size_t) const;
  [[nodiscard]] auto GetNumOfMembers() const { return member_types_.size(); }

  [[nodiscard]] std::string ToString() const override;

  [[nodiscard]] bool Equals(const Type& other) const override;
  [[nodiscard]] bool Equals(const StructType& other) const;

 private:
  std::vector<const Type*> member_types_;
};

}  // namespace brick

#endif  // BRICK_IR_TYPES_STRUCT_TYPE_H_
