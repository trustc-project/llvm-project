//
// Created by xiao on 12/8/25.
//

#ifndef BRICK_ANALYSIS_ICFG_ICFG_PRINTER_H_
#define BRICK_ANALYSIS_ICFG_ICFG_PRINTER_H_

#include <iostream>

namespace brick {

class ICFG;

class IcfgPrinter {
 public:
  static void Print(const ICFG&, std::ostream& = std::cout, size_t indent = 0);
};

}  // namespace brick

#endif  // BRICK_ANALYSIS_ICFG_ICFG_PRINTER_H_
