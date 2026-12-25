find_program(PYTHON3_EXECUTABLE
  NAMES python3 python
  DOC "Path to python3 binary")
if (NOT PYTHON3_EXECUTABLE)
  message(FATAL_ERROR "Could NOT find python3. TrustC tests are disabled.")
endif()

if (NOT CLANG_EXECUTABLE)
  find_program(CLANG_EXECUTABLE
    NAMES clang
    HINTS ${LLVM_TOOLS_BINARY_DIR}
    DOC "Path to clang binary")
endif()
if (NOT CLANG_EXECUTABLE)
  message(FATAL_ERROR "Could NOT find clang. TrustC tests are disabled.")
endif()


add_custom_target(build-trustc-tests)

# The clang driver looks for the 'ikos' tool next to the compiler first, so
# configure the build-tree wrapper there.  This keeps the tests working from
# the build tree without a prior install.
set(TRUSTC_IKOS_BIN_DIR "${LLVM_TOOLS_BINARY_DIR}")
file(MAKE_DIRECTORY "${TRUSTC_IKOS_BIN_DIR}")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/ikos-wrapper.py.in"
               "${TRUSTC_IKOS_BIN_DIR}/ikos" @ONLY)
if(UNIX)
  execute_process(COMMAND chmod +x "${TRUSTC_IKOS_BIN_DIR}/ikos")
endif()

# The verification branch inserts '#include <ikos/analyzer/intrinsic.h>' and
# adds '<clang-dir>/../include' as a system include directory.
get_filename_component(TRUSTC_CLANG_DIR "${CLANG_EXECUTABLE}" DIRECTORY)
get_filename_component(TRUSTC_IKOS_INCLUDE_DST
  "${TRUSTC_CLANG_DIR}/../include/ikos/analyzer" ABSOLUTE)
file(MAKE_DIRECTORY "${TRUSTC_IKOS_INCLUDE_DST}")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../analyzer/include/ikos/analyzer/intrinsic.h"
               "${TRUSTC_IKOS_INCLUDE_DST}/intrinsic.h" COPYONLY)


# IKOS_PP / IKOS_ANALYZER point the build-tree 'ikos' wrapper at the binaries
# built in this project, independently of any installed copy.
# TRUSTC_IKOS_STATUS_FILTER makes the wrapper request 'safe' results as well.
set(TRUSTC_IKOS_ENV
  "IKOS_PREFIX=${CMAKE_BINARY_DIR};IKOS_PP=${CMAKE_BINARY_DIR}/frontend/llvm/ikos-pp${CMAKE_EXECUTABLE_SUFFIX};IKOS_ANALYZER=${CMAKE_BINARY_DIR}/analyzer/ikos-analyzer${CMAKE_EXECUTABLE_SUFFIX};TRUSTC_IKOS_STATUS_FILTER=*;PATH=${TRUSTC_CLANG_DIR}:${CMAKE_BINARY_DIR}/bin:$ENV{PATH}")

# Each suite is a single CTest that globs all of its .tc files.  Expectation
# declarations live in the leading comment block of each .tc file:
#   * Expect: <line> <status> <message substring> [*count]
#   * Reject: <line>: <compile-error substring>
function(add_trustc_suite suite)
  add_test(NAME "trustc-ikos-${suite}"
           WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
           COMMAND ${PYTHON3_EXECUTABLE}
             "${CMAKE_CURRENT_SOURCE_DIR}/run_regression.py"
             --clang "${CLANG_EXECUTABLE}"
             --suite "${suite}")
  set_tests_properties("trustc-ikos-${suite}" PROPERTIES
    ENVIRONMENT "${TRUSTC_IKOS_ENV}")
endfunction()

add_trustc_suite(smoke)
add_trustc_suite(acsl)
