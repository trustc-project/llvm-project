# TrustC memsafe: clang frontend plugin (libKnitC.so) + runtime (libmemsafe.a).
# Enabled only when the clang build is configured with -DENABLE_MEMSAFE=ON.
add_subdirectory(antlr)
add_subdirectory(plugin)
add_subdirectory(runtime)

# clang's own resource dir (build tree): .../build/lib/clang/<CLANG_VERSION>
set(MEMSAFE_RESOURCE_DIR "${LLVM_BINARY_DIR}/lib/clang/${CLANG_VERSION}")

# Copy the three artifacts into the resource dir after they are built, so
# `clang -fmemsafe` (which reads them from ResourceDir) works right after `make`.
# NOTE: a custom TARGET (POST_BUILD) hook can only attach to a target created in
# the SAME directory; KnitC/memsafe live in subdirs, so we use a standalone
# custom target whose DEPENDS resolves the cross-directory targets. Generator
# expressions $<TARGET_FILE:...> also resolve cross-directory.
add_custom_target(memsafe-install ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${MEMSAFE_RESOURCE_DIR}/include"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:KnitC>"
          "${MEMSAFE_RESOURCE_DIR}/libKnitC.so"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:memsafe>"
          "${MEMSAFE_RESOURCE_DIR}/libmemsafe.a"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/runtime/memsafe_api.h"
          "${MEMSAFE_RESOURCE_DIR}/include/memsafe_api.h"
  DEPENDS KnitC memsafe
  COMMENT "memsafe: installing libKnitC.so / libmemsafe.a / memsafe_api.h into resource dir"
  VERBATIM)

# `make install` / distribution rules (resource-dir-relative, matching clang).
install(FILES "$<TARGET_FILE:KnitC>"
        DESTINATION "lib/clang/${CLANG_VERSION}")
install(FILES "$<TARGET_FILE:memsafe>"
        DESTINATION "lib/clang/${CLANG_VERSION}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/runtime/memsafe_api.h"
        DESTINATION "lib/clang/${CLANG_VERSION}/include")
