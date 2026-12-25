add_library(ir_printer function_printer.cc program_printer.cc expr_printer.cc)

target_link_directories(ir_printer PRIVATE absl::strings fmt::fmt)

target_link_libraries(ir_printer PRIVATE ir)

