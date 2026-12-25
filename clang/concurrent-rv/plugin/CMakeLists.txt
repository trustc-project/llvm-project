# libConcurrentRV.so — clang frontend plugin (concurrent runtime verification).
# Built INSIDE the clang tree; loaded by `clang -frv` (driver pushes -load).
cmake_minimum_required(VERSION 3.7)
project(ConcurrentRV CXX)

file(GLOB_RECURSE ALL_SOURCE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/c/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cxx/*.cpp)

add_library(ConcurrentRV MODULE ${ALL_SOURCE})

target_include_directories(ConcurrentRV PRIVATE
    ${LLVM_INCLUDE_DIRS}
    ${CLANG_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../antlr/include)

target_compile_options(ConcurrentRV PRIVATE -fno-rtti)
target_compile_definitions(ConcurrentRV PRIVATE ENABLE_TC=1)

# Safe linkage: crv_antlr (own lib) + raw dynamic-matcher archive only.
target_link_libraries(ConcurrentRV PRIVATE crv_antlr)
target_link_libraries(ConcurrentRV PRIVATE
    "${CMAKE_BINARY_DIR}/lib/libclangDynamicASTMatchers.a")
add_dependencies(ConcurrentRV clangDynamicASTMatchers)

# dlopen plugin: keep clang/LLVM symbols undefined (resolved by host clang).
string(REPLACE "-Wl,-z,defs" "" CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,undefs")

set_target_properties(ConcurrentRV PROPERTIES OUTPUT_NAME ConcurrentRV)
