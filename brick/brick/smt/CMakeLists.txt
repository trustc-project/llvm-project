add_subdirectory(solvers)

add_library(smt solver_factory.cc)

target_link_libraries(smt PRIVATE solvers)
