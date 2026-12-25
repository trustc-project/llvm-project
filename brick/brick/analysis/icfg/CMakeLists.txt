add_library(icfg icfg.cc icfg_builder.cc icfg_printer.cc)

target_link_libraries(icfg PRIVATE ir ir_printer)

target_link_libraries(icfg PRIVATE absl::flat_hash_map absl::strings absl::flat_hash_set fmt::fmt)