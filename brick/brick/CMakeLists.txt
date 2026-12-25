
include_directories(${PROJECT_SOURCE_DIR})

add_subdirectory(config)
add_subdirectory(frontend)
add_subdirectory(ir)
add_subdirectory(ir_printer)
add_subdirectory(analysis)
add_subdirectory(smt)

add_executable(brick main.cc)

target_link_libraries(brick PRIVATE ir_printer frontend config analysis)

target_link_libraries(brick PRIVATE absl::log_initialize)

install(TARGETS brick RUNTIME DESTINATION bin)
