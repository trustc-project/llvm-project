//
// Created by xiaoguo on 11/22/25.
//

#ifndef BRICK_IR_LITERALS_STRING_H_
#define BRICK_IR_LITERALS_STRING_H_

#include <string>

#include "brick/ir/literal.h"
#include "brick/ir/types/string_type.h"
#include "fmt/format.h"

namespace brick {

class String final : public Literal {
 public:
  explicit String(std::string str)
      : Literal(StringType::Get()), str_(std::move(str)) {}

  static String* Get(const std::string&);

  [[nodiscard]] std::string ToString() const override {
    return fmt::format("\"{}\"", str_);
  }

  [[nodiscard]] auto begin() const { return str_.begin(); }
  [[nodiscard]] auto end() const { return str_.end(); }

 private:
  const std::string str_;
};

}  // namespace brick

#endif  // BRICK_IR_LITERALS_STRING_H_
