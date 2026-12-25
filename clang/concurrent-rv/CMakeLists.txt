# TrustC concurrent-rv: plugin (libConcurrentRV.so) + runtime (librv_monitor.a).
add_subdirectory(antlr)
add_subdirectory(plugin)
add_subdirectory(runtime)
add_subdirectory(cmop-rv)

set(CRV_RESOURCE_DIR "${LLVM_BINARY_DIR}/lib/clang/${CLANG_VERSION}")

add_custom_target(concurrent-rv-install ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CRV_RESOURCE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CRV_RESOURCE_DIR}/cmake"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CRV_RESOURCE_DIR}/bin"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CRV_RESOURCE_DIR}/concurrent-rv/mop"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:ConcurrentRV>" "${CRV_RESOURCE_DIR}/libConcurrentRV.so"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:rv_monitor>" "${CRV_RESOURCE_DIR}/librv_monitor.a"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ConcurrentRV.cmake"
          "${CRV_RESOURCE_DIR}/cmake/ConcurrentRV.cmake"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-scan"
          "${CRV_RESOURCE_DIR}/bin/crv-scan"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-cc"
          "${CRV_RESOURCE_DIR}/bin/crv-cc"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-c++"
          "${CRV_RESOURCE_DIR}/bin/crv-c++"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-ikos-merge.py"
          "${CRV_RESOURCE_DIR}/bin/crv-ikos-merge.py"
  # Also drop the user-facing wrappers in <build>/bin so a clang used straight
  # out of the build tree has them on PATH next to it. crv-ikos-merge.py stays
  # in the resource dir only: it is crv-scan's internal helper, and crv-scan
  # falls back to <resource-dir>/bin for it.
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-scan"
          "${LLVM_BINARY_DIR}/bin/crv-scan"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-cc"
          "${LLVM_BINARY_DIR}/bin/crv-cc"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-c++"
          "${LLVM_BINARY_DIR}/bin/crv-c++"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/mop/crv_default.mop"
          "${CRV_RESOURCE_DIR}/concurrent-rv/mop/crv_default.mop"
  DEPENDS ConcurrentRV rv_monitor
  COMMENT "concurrent-rv: installing libConcurrentRV.so / librv_monitor.a / ConcurrentRV.cmake / crv-scan / crv-cc / crv-c++ / crv-ikos-merge.py / crv_default.mop into resource dir"
  VERBATIM)

install(FILES "$<TARGET_FILE:ConcurrentRV>" DESTINATION "lib/clang/${CLANG_VERSION}")
install(FILES "$<TARGET_FILE:rv_monitor>" DESTINATION "lib/clang/${CLANG_VERSION}")

# Project-mode wrappers / default .mop, co-located with the plugin+runtime, so an
# *installed* clang (<prefix>/bin/clang) is self-contained too, not only a clang
# run straight out of the build tree.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ConcurrentRV.cmake"
        DESTINATION "lib/clang/${CLANG_VERSION}/cmake")
install(PROGRAMS "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-scan"
                "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-cc"
                "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-c++"
        DESTINATION "lib/clang/${CLANG_VERSION}/bin")
install(PROGRAMS "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-ikos-merge.py"
        DESTINATION "lib/clang/${CLANG_VERSION}/bin")
# ...and again in <prefix>/bin, which is on PATH — so the project-mode wrappers
# can be called as plain `crv-scan`, no resource-dir prefix.
# crv-ikos-merge.py is deliberately NOT installed here: it is crv-scan's
# internal helper (crv-scan falls back to <resource-dir>/bin for it), not a
# user-facing command.
install(PROGRAMS "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-scan"
                "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-cc"
                "${CMAKE_CURRENT_SOURCE_DIR}/bin/crv-c++"
        DESTINATION bin)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/mop/crv_default.mop"
        DESTINATION "lib/clang/${CLANG_VERSION}/concurrent-rv/mop")

# Also build & install cmop/rv-monitor (Java/Maven tools) into the resource
# dir, so `clang -frv` finds them with no PATH/env setup (when Java/Maven exist).
# `crv-tools-install` stages them into the *build* resource dir; install that
# staged tree into the prefix as well. Without it, an installed clang cannot
# locate cmop/rv-monitor and needs CLANG_RV_CMOP / CLANG_RV_RV_MONITOR.
if(TARGET crv-tools-install)
  add_dependencies(concurrent-rv-install crv-tools-install)
  set(CRV_TOOLS_RESOURCE "${LLVM_BINARY_DIR}/lib/clang/${CLANG_VERSION}/cmop-rv")
  install(DIRECTORY "${CRV_TOOLS_RESOURCE}/"
          DESTINATION "lib/clang/${CLANG_VERSION}/cmop-rv"
          USE_SOURCE_PERMISSIONS)
endif()
