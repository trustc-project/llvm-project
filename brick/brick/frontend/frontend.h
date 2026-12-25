//
// Created by xiaoguo on 10/26/25.
//

#ifndef BRICK_FRONTEND_FRONTEND_H_
#define BRICK_FRONTEND_FRONTEND_H_

#include <memory>

#include "absl/container/flat_hash_set.h"
#include "brick/ir/program.h"

namespace brick {

class Frontend {
 public:
  virtual ~Frontend() = default;
  virtual std::unique_ptr<Program> BuildIr(
      const absl::flat_hash_set<std::string>&) = 0;
};

}  // namespace brick

#endif  // BRICK_FRONTEND_FRONTEND_H_
