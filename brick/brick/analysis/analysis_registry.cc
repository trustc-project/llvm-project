//
// Created by xiaoguo on 11/22/25.
//

#include "brick/analysis/analysis_registry.h"

#include "brick/analysis/assert/assert_checker.h"
#include "brick/analysis/icfg/icfg_builder.h"
#include "brick/analysis/loop/loop_info_wrapper.h"
#include "brick/analysis/reach/reachability_analyzer.h"

namespace brick {

absl::flat_hash_map<std::string, AnalysisRegistry::Creator>
    AnalysisRegistry::creators_;

static const AnalysisRegister<IcfgBuilder> kIcfgReg __attribute__((unused));
static const AnalysisRegister<ReachabilityAnalyzer> kReachReg
    __attribute__((unused));
static const AnalysisRegister<LoopInfoWrapper> kLoopInfoReg
    __attribute__((unused));

static const AnalysisRegister<AssertChecker> kAssertReg __attribute__((unused));

}  // namespace brick
