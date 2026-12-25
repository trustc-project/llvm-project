add_library(loop loop_info.cc loop_info_wrapper.cc)

target_link_libraries(loop PRIVATE absl::flat_hash_map absl::strings absl::flat_hash_set fmt::fmt)