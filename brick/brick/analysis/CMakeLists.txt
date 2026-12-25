add_subdirectory(loop)
add_subdirectory(icfg)
add_subdirectory(reach)
add_subdirectory(assert)

add_library(analysis analysis_registry.cc)

target_link_libraries(analysis PRIVATE loop reach icfg assert)

target_link_libraries(analysis PUBLIC absl::flat_hash_map absl::flat_hash_set)
