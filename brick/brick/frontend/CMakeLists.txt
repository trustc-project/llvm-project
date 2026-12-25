add_subdirectory(llvm)
# add_subdirectory(c)

add_library(frontend frontend_factory.cc)

target_link_libraries(frontend PRIVATE frontend-llvm)

target_link_libraries(frontend PRIVATE absl::flat_hash_set)