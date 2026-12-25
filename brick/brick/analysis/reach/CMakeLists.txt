add_library(reach reachability_analyzer.cc)

target_link_libraries(reach PRIVATE icfg)
target_link_libraries(reach PRIVATE smt)
target_link_libraries(reach PRIVATE absl::flat_hash_map absl::strings absl::flat_hash_set fmt::fmt)
