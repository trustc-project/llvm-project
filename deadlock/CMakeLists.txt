cmake_minimum_required(VERSION 3.15)
project(TrustC-Deadlock-Detection VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${CMAKE_SOURCE_DIR}/include)
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})

add_definitions(${LLVM_DEFINITIONS_LIST})

# Match the LLVM build's RTTI/EH flags.
# NOTE: LLVMConfig.cmake may claim LLVM_ENABLE_RTTI=ON, but libLLVM*.so does
# NOT export typeinfo symbols (hidden visibility by GCC default), so linking
# trustc-deadlock against llvm::cl::OptionValueCopy fails with
# "undefined reference to typeinfo for llvm::cl::GenericOptionValue".
# Force -fno-rtti -fno-exceptions unconditionally to match the actual
# libLLVM binary layout (both 9/2 and 9/8 builds succeeded with these flags).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-fno-rtti -fno-exceptions)
endif()

# Core library
add_library(deadlock_core STATIC
    src/LockRepresentation.cpp
    src/LockGraph.cpp
    src/DeadlockDetector.cpp
    src/LocksetAnalysis.cpp
    src/ThreadAnalysis.cpp
    src/DeadlockAnalysis.cpp
    src/ConcurrencyModel.cpp
    src/Utils.cpp
)
set_target_properties(deadlock_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(deadlock_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${LLVM_INCLUDE_DIRS}
)

llvm_map_components_to_libnames(LLVM_LIBS
    Core
    Support
    IRReader
    Passes
    Target
    AsmParser
    Analysis
)

target_link_libraries(deadlock_core PUBLIC ${LLVM_LIBS})

# Executable
add_executable(trustc-deadlock src/main.cpp)
target_link_libraries(trustc-deadlock PRIVATE deadlock_core)

# LLVM Pass (shared library)
add_library(deadlock_pass SHARED src/DeadlockPass.cpp)
target_link_libraries(deadlock_pass PRIVATE deadlock_core)
set_target_properties(deadlock_pass PROPERTIES
    PREFIX ""
    SUFFIX ".so"
)

# Tests (only if test file exists)
if(EXISTS "${CMAKE_SOURCE_DIR}/test/DeadlockTest.cpp")
  enable_testing()
  add_executable(deadlock_test test/DeadlockTest.cpp)
  target_link_libraries(deadlock_test PRIVATE deadlock_core)
  add_test(NAME deadlock_unit_tests COMMAND deadlock_test)
endif()

# Test programs (C files)
set(TEST_PROGRAMS
    test_programs/simple_deadlock.c
    test_programs/complex_deadlock.c
    test_programs/no_deadlock.c
)

foreach(TEST_PROG ${TEST_PROGRAMS})
    get_filename_component(TEST_NAME ${TEST_PROG} NAME_WE)
    add_library(${TEST_NAME}_lib SHARED ${TEST_PROG})
    target_compile_options(${TEST_NAME}_lib PRIVATE -fPIC)
endforeach()
