//
// Created by xiaog on 11/5/25.
//

#include "brick/ir/literals/floating_point.h"

#include <memory>

#include "absl/container/node_hash_map.h"

namespace brick {

Float* Float::Get(const float value) {
  static absl::node_hash_map<float, Float> floats;
  return &floats.try_emplace(value, value).first->second;
}

Double* Double::Get(const double value) {
  static absl::node_hash_map<double, Double> doubles;
  return &doubles.try_emplace(value, value).first->second;
}

}  // namespace brick