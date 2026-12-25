//
// Created by xiaoguo on 11/22/25.
//

#include "brick/ir/literals/string.h"

#include <memory>
#include <vector>

namespace brick {

String* String::Get(const std::string& s) {
  static std::vector<std::unique_ptr<String>> strings;
  auto str = new String(s);
  strings.emplace_back(str);
  return str;
}

}  // namespace brick