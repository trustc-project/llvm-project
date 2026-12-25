# concurrent-rv runtime: static archive (librv_monitor.a).
cmake_minimum_required(VERSION 3.7)
project(rv_monitor C CXX)

file(GLOB RUNTIME_C ${CMAKE_CURRENT_SOURCE_DIR}/*.c)
file(GLOB RUNTIME_CXX ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)
add_library(rv_monitor STATIC ${RUNTIME_C} ${RUNTIME_CXX})
target_include_directories(rv_monitor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(rv_monitor PROPERTIES OUTPUT_NAME rv_monitor)
# 并发运行时需 pthread
find_package(Threads REQUIRED)
target_link_libraries(rv_monitor PUBLIC Threads::Threads)
