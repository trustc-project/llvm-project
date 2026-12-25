# libKnitC.so — clang frontend plugin (memsafe instrumentation).
# Built INSIDE the clang tree: clang/LLVM headers come from the in-tree vars,
# NOT find_package(Clang). The .so is loaded by `clang -Xclang -load ...`.
#
# CRITICAL (risk #1): do NOT let clang/LLVM get statically linked into this .so.
# Link only `antlr` (our own static lib, no LLVM) + the RAW
# libclangDynamicASTMatchers.a archive (file path, never the cmake target — the
# target would drag in libLLVMSupport statically and cause
# "Option '...' registered more than once"). Every other clang/LLVM symbol stays
# undefined and is resolved from the host clang at dlopen time.
#
# Note on flags: matches the proven aspectcc build — only -fno-rtti (host clang
# is LLVM_ENABLE_RTTI=OFF). Do NOT add -fno-exceptions: the linked antlr/ANTLR4
# runtime uses exceptions and RTTI, compiled in its own objects.
cmake_minimum_required(VERSION 3.7)
project(KnitC CXX)

file(GLOB_RECURSE ALL_SOURCE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/c/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cxx/*.cpp)

add_library(KnitC SHARED ${ALL_SOURCE})

target_include_directories(KnitC PRIVATE
    ${LLVM_INCLUDE_DIRS}
    ${CLANG_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Match host ABI: TC is built with -fno-rtti and -DENABLE_TC=1.
target_compile_options(KnitC PRIVATE -fno-rtti)
target_compile_definitions(KnitC PRIVATE ENABLE_TC=1)

# Safe linkage: antlr (own lib) + raw dynamic-matcher archive only.
target_link_libraries(KnitC PRIVATE antlr)
target_link_libraries(KnitC PRIVATE
    "${CMAKE_BINARY_DIR}/lib/libclangDynamicASTMatchers.a")

# The raw .a above is linked by FILE PATH, so CMake does not implicitly order
# KnitC after the target that produces it. In a fresh build (clean build dir)
# the archive may not exist yet when KnitC links -> failure. Declare the build
# order explicitly. (Depends on the target, never links it into the .so.)
add_dependencies(KnitC clangDynamicASTMatchers)

# The clang/LLVM build injects -Wl,-z,defs (no-undefined) into shared-link flags
# (llvm/cmake/modules/HandleLLVMOptions.cmake), but this .so is a dlopen-loaded
# plugin whose clang/LLVM symbols are *meant* to stay undefined until the host
# clang resolves them at load time. Strip -z defs and append -z undefs directly
# to CMAKE_SHARED_LINKER_FLAGS (same flag block) so undefs wins the ordering.
string(REPLACE "-Wl,-z,defs" "" CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,undefs")

set_target_properties(KnitC PROPERTIES OUTPUT_NAME KnitC)
