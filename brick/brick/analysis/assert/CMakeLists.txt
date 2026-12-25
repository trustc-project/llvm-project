add_library(assert assert_checker.cc)

target_link_libraries(assert PRIVATE icfg)
target_link_libraries(assert PRIVATE smt)
target_link_libraries(assert PRIVATE absl::flat_hash_map absl::strings absl::flat_hash_set fmt::fmt)
