add_library(config config.cc cmdline.cc)

target_link_libraries(config PRIVATE absl::flat_hash_map absl::flat_hash_set absl::strings absl::log)

target_link_libraries(config PRIVATE CLI11::CLI11 fmt::fmt)
