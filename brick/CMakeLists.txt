cmake_minimum_required(VERSION 3.20.0)
project(BRICK)

# LLVM's external-project helper supplies LLVM_BINARY_DIR. Reuse its package
# configuration when BRICK is part of the unified TrustC build.
if(NOT LLVM_DIR AND LLVM_BINARY_DIR)
  set(LLVM_DIR "${LLVM_BINARY_DIR}/lib/cmake/llvm")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(third-party)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
add_subdirectory(brick)

