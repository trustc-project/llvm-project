add_library(solvers z3_solver.cc)

target_link_libraries(solvers PUBLIC absl::flat_hash_map absl::flat_hash_set fmt::fmt)


target_link_libraries(solvers PUBLIC brick::z3)


target_link_libraries(solvers PRIVATE ir)
