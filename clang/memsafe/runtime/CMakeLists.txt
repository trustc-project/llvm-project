# memsafe runtime: pure-C static archive (libmemsafe.a).
# Builds standalone (`cmake -S runtime -B build && make`) and as add_subdirectory.
cmake_minimum_required(VERSION 3.7)
project(memsafe_runtime C)

set(CMAKE_C_STANDARD 11)

add_library(memsafe STATIC
    memsafe.c
    memsafe_common/ms_shadow.c
    memsafe_common/ms_report.c
    memsafe_temporal/temporal.c
    memsafe_spatial/spatial.c)

target_compile_definitions(memsafe PRIVATE
    MEMSAFE_ENABLE_TEMPORAL MEMSAFE_ENABLE_SPATIAL)
target_include_directories(memsafe PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/memsafe_common
    ${CMAKE_CURRENT_SOURCE_DIR}/memsafe_temporal
    ${CMAKE_CURRENT_SOURCE_DIR}/memsafe_spatial)
set_target_properties(memsafe PROPERTIES OUTPUT_NAME memsafe)
