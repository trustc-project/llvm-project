//
// Created by xiao on 5/6/26.
//

#ifndef BRICK_FRONTEND_FRONTEND_FACTORY_H_
#define BRICK_FRONTEND_FRONTEND_FACTORY_H_

#include "brick/frontend/frontend.h"

namespace brick {

enum Language { kC, kLlvm, kRust };

class FrontendFactory {
 public:
  static std::unique_ptr<Frontend> Create(Language);
};

}  // namespace brick

#endif  // BRICK_FRONTEND_FRONTEND_FACTORY_H_
