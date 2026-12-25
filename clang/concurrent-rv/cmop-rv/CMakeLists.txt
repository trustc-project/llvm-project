# cmop + rv-monitor: Java/Maven property-spec tools, vendored here.
# Built with `mvn package` and installed into the clang resource dir so
# `clang -frv=<mop>` finds them with NO PATH / env setup.
# Skipped (with a warning) if Java/Maven are unavailable — in that case the
# user must pre-install cmop/rv-monitor (CLANG_RV_CMOP/CLANG_RV_RV_MONITOR or PATH).
# rv-monitor's llvmaop module (needs LLVM6) is NOT in the top-level <modules>,
# so `mvn package` here does not require LLVM6.

find_program(CRV_JAVA_BIN java)
find_program(CRV_MVN_BIN mvn)

set(CRV_TOOLS_RESOURCE "${LLVM_BINARY_DIR}/lib/clang/${CLANG_VERSION}/cmop-rv")

if(NOT (CRV_JAVA_BIN AND CRV_MVN_BIN))
  message(WARNING "concurrent-rv: Java/Maven not found (need 'java' and 'mvn' on PATH). "
    "cmop/rv-monitor will NOT be built; `clang -frv` then needs them pre-installed "
    "(set CLANG_RV_CMOP / CLANG_RV_RV_MONITOR, or put cmop/rv-monitor on PATH).")
else()
  set(CRV_CMOP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/cmop)
  set(CRV_RVM_SRC  ${CMAKE_CURRENT_SOURCE_DIR}/rv-monitor)

  # cmop -> target/release/javamop (JavaMOP wrapper + libs)
  # -Dmaven.test.skip=true is required here
  add_custom_target(crv-build-cmop
    COMMAND ${CRV_MVN_BIN} -q -Dmaven.test.skip=true package
    WORKING_DIRECTORY ${CRV_CMOP_SRC}
    BYPRODUCTS ${CRV_CMOP_SRC}/target/release/javamop
    COMMENT "concurrent-rv: building cmop (mvn package)")

  # rv-monitor -> target/release/rv-monitor
  # Must use -DskipTests, NOT -Dmaven.test.skip=true. -DskipDocs must not be passed
  # either.
  add_custom_target(crv-build-rvmonitor
    COMMAND ${CRV_MVN_BIN} -q -DskipTests package
    WORKING_DIRECTORY ${CRV_RVM_SRC}
    BYPRODUCTS ${CRV_RVM_SRC}/target/release/rv-monitor
    COMMENT "concurrent-rv: building rv-monitor (mvn package)")

  # Install into resource dir, preserving the layout the wrappers expect:
  #   <dest>/cmop/bin/cmop  ->  <dest>/cmop/target/release/javamop/.../javamop
  #   <dest>/rv-monitor/target/release/rv-monitor/bin/rv-monitor
  add_custom_target(crv-tools-install
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${CRV_TOOLS_RESOURCE}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CRV_TOOLS_RESOURCE}/cmop
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CRV_TOOLS_RESOURCE}/rv-monitor
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CRV_CMOP_SRC}/bin                   ${CRV_TOOLS_RESOURCE}/cmop/bin
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CRV_CMOP_SRC}/target/release/javamop ${CRV_TOOLS_RESOURCE}/cmop/target/release/javamop
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CRV_RVM_SRC}/target/release/rv-monitor ${CRV_TOOLS_RESOURCE}/rv-monitor/target/release/rv-monitor
    DEPENDS crv-build-cmop crv-build-rvmonitor
    COMMENT "concurrent-rv: installing cmop/rv-monitor into resource dir")
endif()
