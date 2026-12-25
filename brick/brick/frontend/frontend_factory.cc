//
// Created by xiao on 5/6/26.
//

#include "brick/frontend/frontend_factory.h"

#include "brick/frontend/llvm/llvm_frontend.h"

namespace brick {

std::unique_ptr<Frontend> FrontendFactory::Create(Language const lang) {
  using namespace std;
  switch (lang) {
    case kLlvm:
      return make_unique<LlvmFrontend>();
    default:
      assert(0 && "this line shouldn't be reached");
  }
}

}  // namespace brick
