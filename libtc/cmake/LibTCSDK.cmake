file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" LIBTC_SDK_VERSION LIMIT_COUNT 1)
# Relative destinations are needed by both CPack and relocatable packages.
foreach(dir CMAKE_INSTALL_LIBDIR CMAKE_INSTALL_INCLUDEDIR CMAKE_INSTALL_DATADIR)
  if(IS_ABSOLUTE "${${dir}}")
    message(FATAL_ERROR "${dir} must be relative to CMAKE_INSTALL_PREFIX")
  endif()
endforeach()
set(LIBTC_COMPILER_IDENTITY "unrecorded")
set(LIBTC_TARGET "unrecorded")
if(LIBTC_STANDALONE)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/tc-sdk-probe.tc"
    "#include <tc_type_traits.th>\n_Safe int main(void) { return 0; }\n")
  execute_process(COMMAND "${CMAKE_C_COMPILER}" -x tc -fsyntax-only
    "${CMAKE_CURRENT_BINARY_DIR}/tc-sdk-probe.tc"
    RESULT_VARIABLE probe_result ERROR_VARIABLE probe_error)
  if(NOT probe_result EQUAL 0)
    message(FATAL_ERROR "A TrustC compiler with .tc support and matching resource headers is required:\n${probe_error}")
  endif()
  execute_process(COMMAND "${CMAKE_C_COMPILER}" --version
    OUTPUT_VARIABLE compiler_version)
  string(REGEX MATCH "^[^\n\r]*" LIBTC_COMPILER_IDENTITY "${compiler_version}")
  execute_process(COMMAND "${CMAKE_C_COMPILER}" -dumpmachine
    OUTPUT_VARIABLE LIBTC_TARGET OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
set(LIBTC_SOURCE_REVISION "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
  execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE LIBTC_SOURCE_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
endif()
configure_package_config_file(
  cmake/LibTCConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/LibTCConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/LibTC")
# No cross-version ABI compatibility is promised for this development SDK.
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/LibTCConfigVersion.cmake"
  VERSION "${LIBTC_SDK_VERSION}" COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/LibTCConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/LibTCConfigVersion.cmake"
  cmake/TrustCBuild.cmake DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/LibTC")
install(EXPORT LibTCTargets NAMESPACE TrustC::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/LibTC")
file(RELATIVE_PATH LIBTC_PC_TO_PREFIX
  "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
configure_file(cmake/libtc.pc.in "${CMAKE_CURRENT_BINARY_DIR}/libtc.pc" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/libtc.pc"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
configure_file(cmake/sdk-info.txt.in "${CMAKE_CURRENT_BINARY_DIR}/sdk-info.txt" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sdk-info.txt" README.md
  DESTINATION "${CMAKE_INSTALL_DATADIR}/libtc")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../llvm/LICENSE.TXT"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/libtc")
install(DIRECTORY examples/ DESTINATION "${CMAKE_INSTALL_DATADIR}/libtc/examples")
if(LIBTC_STANDALONE)
  set(CPACK_PACKAGE_NAME "libtc-sdk")
  set(CPACK_PACKAGE_VERSION "${LIBTC_SDK_VERSION}")
  set(CPACK_PACKAGE_FILE_NAME "libtc-sdk-${LIBTC_SDK_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
  set(CPACK_GENERATOR TGZ)
  set(CPACK_PACKAGE_CHECKSUM SHA256)
  set(CPACK_VERBATIM_VARIABLES YES)
  include(CPack)
  include(CTest)
  if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME libtc-sdk-install
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test/sdk/install_test.py"
      --build "${CMAKE_CURRENT_BINARY_DIR}" --compiler "${CMAKE_C_COMPILER}")
    set_tests_properties(libtc-sdk-install PROPERTIES TIMEOUT 300)
  endif()
endif()
