# ConcurrentRV.cmake — initial-cache script for project-level `clang -frv*`.
# Usage (option A — env vars, order-independent; also what crv-cc uses):
#   RV_MOP=/abs/prop.mop [RV_CONCURRENT=1] [RV_DEADLOCK=1] [RV_DATARACE=1] \
#     [RV_IKOS=1] \
#     cmake -C $(clang --print-resource-dir)/cmake/ConcurrentRV.cmake \
#           -DCMAKE_C_COMPILER=clang -B build -S .
# Usage (option B — -D vars MUST precede -C on the command line):
#   cmake -DRV_MOP=/abs/prop.mop [-DRV_DEADLOCK=ON] [-DRV_DATARACE=ON] \
#         [-DRV_IKOS=ON] \
#         -C $(clang --print-resource-dir)/cmake/ConcurrentRV.cmake \
#         -DCMAKE_C_COMPILER=clang -B build -S .
#   cmake --build build
#
# RV_MOP is optional: with only RV_DEADLOCK / RV_DATARACE the built-in default
# mop (crv_default.mop from the resource dir) is used, so the detectors work in
# project mode without a user property. At least one of RV_MOP / RV_DEADLOCK /
# RV_DATARACE must be set.
#
# Pre-generates the aspect ONCE (by invoking driver single-file mode on a
# dummy), then sets CMAKE_C/CXX_FLAGS to use -frv + -frv-aspect-dir (shared
# aspect, no per-file pipeline) and CMAKE_EXE_LINKER_FLAGS to link the runtime.

# Locate clang (the one configured as CMAKE_C_COMPILER, else 'clang') + resource dir.
if(CMAKE_C_COMPILER)
  set(_RV_CLANG "${CMAKE_C_COMPILER}")
else()
  set(_RV_CLANG "clang")
endif()
execute_process(COMMAND "${_RV_CLANG}" --print-resource-dir OUTPUT_VARIABLE _RV_RESDIR OUTPUT_STRIP_TRAILING_WHITESPACE)

# cmake applies -D and -C in command-line order, so a -D var is only visible
# inside this -C script if it appears BEFORE -C on the command line. To make the
# wrapper order-independent (and consistent with crv-cc), fall back to the
# environment for every option.
if(NOT RV_MOP)
  set(RV_MOP "$ENV{RV_MOP}")
endif()
if(NOT RV_CONCURRENT)
  set(RV_CONCURRENT "$ENV{RV_CONCURRENT}")
endif()
if(NOT RV_DEADLOCK)
  set(RV_DEADLOCK "$ENV{RV_DEADLOCK}")
endif()
if(NOT RV_DATARACE)
  set(RV_DATARACE "$ENV{RV_DATARACE}")
endif()
if(NOT RV_IKOS)
  set(RV_IKOS "$ENV{RV_IKOS}")
endif()

# Determine the mop: user mop if given, else built-in default (standalone detectors).
if(RV_MOP)
  get_filename_component(_RV_MOP_ABS "${RV_MOP}" ABSOLUTE)
else()
  if(NOT RV_DEADLOCK AND NOT RV_DATARACE)
    message(FATAL_ERROR "ConcurrentRV.cmake: set -DRV_MOP=<prop.mop> and/or -DRV_DEADLOCK=ON / -DRV_DATARACE=ON")
  endif()
  set(_RV_MOP_ABS "${_RV_RESDIR}/concurrent-rv/mop/crv_default.mop")
endif()
get_filename_component(_RV_PREFIX "${_RV_MOP_ABS}" NAME_WE)

if(NOT RV_ASPECT_DIR)
  set(RV_ASPECT_DIR "${CMAKE_BINARY_DIR}/crv-aspect")
endif()

# 1) Pre-generate aspect once via driver single-file mode on a dummy.
file(MAKE_DIRECTORY "${RV_ASPECT_DIR}")
set(_RV_DUMMY "${RV_ASPECT_DIR}/_dummy.c")
file(WRITE "${_RV_DUMMY}" "int main(void){return 0;}\n")
set(_RV_FRV_FLAGS -frv="${_RV_MOP_ABS}")
if(RV_CONCURRENT)
  list(APPEND _RV_FRV_FLAGS -frv-concurrent)
endif()
if(RV_DEADLOCK)
  list(APPEND _RV_FRV_FLAGS -frv-deadlock)
endif()
if(RV_DATARACE)
  list(APPEND _RV_FRV_FLAGS -frv-datarace)
endif()
# RV_IKOS: pre-run IKOS buffer-overflow analysis per TU, prune provably safe
# array accesses. Every TU rewrites <aspect-dir>/ikos_result.json, so parallel
# builds can race on it — build serially (cmake --build build -j 1) for exact
# pruning.
if(RV_IKOS)
  list(APPEND _RV_FRV_FLAGS -frv-ikos)
endif()
execute_process(
  COMMAND "${_RV_CLANG}" ${_RV_FRV_FLAGS} "${_RV_DUMMY}" -c -o "${RV_ASPECT_DIR}/_dummy.o"
  WORKING_DIRECTORY "${RV_ASPECT_DIR}"
  RESULT_VARIABLE _RV_GEN_RC)
if(NOT _RV_GEN_RC EQUAL 0)
  message(FATAL_ERROR "ConcurrentRV: aspect pre-generation failed (rc=${_RV_GEN_RC}). Ensure Java 8 + cmop/rv-monitor available.")
endif()
# Driver single-file mode emitted aspect into <prefix>aspect/ next to dummy.c
# (named after the .mop stem, e.g. prop.mop -> propaspect/).
set(_RV_EMITTED "${RV_ASPECT_DIR}/${_RV_PREFIX}aspect")
if(NOT EXISTS "${_RV_EMITTED}/${_RV_PREFIX}MonitorAspect.ah")
  message(FATAL_ERROR "ConcurrentRV: expected ${_RV_EMITTED}/${_RV_PREFIX}MonitorAspect.ah not found")
endif()
# Move the emitted aspect files to RV_ASPECT_DIR root (so -frv-aspect-dir=<RV_ASPECT_DIR>).
file(GLOB _RV_FILES "${_RV_EMITTED}/*")
foreach(f ${_RV_FILES})
  file(COPY "${f}" DESTINATION "${RV_ASPECT_DIR}")
endforeach()
# Cleanup: remove the emitted directory and dummy files (no longer needed)
file(REMOVE_RECURSE "${_RV_EMITTED}")
file(REMOVE "${_RV_DUMMY}" "${RV_ASPECT_DIR}/_dummy.o")

# 2) Compile flags: -frv + -frv-aspect-dir (shared aspect) + detector enables.
set(_RV_FLAG "-frv=${_RV_MOP_ABS} -frv-aspect-dir=${RV_ASPECT_DIR}")
if(RV_CONCURRENT)
  string(APPEND _RV_FLAG " -frv-concurrent")
endif()
if(RV_DEADLOCK)
  string(APPEND _RV_FLAG " -frv-deadlock")
endif()
if(RV_DATARACE)
  string(APPEND _RV_FLAG " -frv-datarace")
endif()
if(RV_IKOS)
  string(APPEND _RV_FLAG " -frv-ikos")
endif()
set(CMAKE_C_FLAGS "${_RV_FLAG} ${CMAKE_C_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "${_RV_FLAG} ${CMAKE_CXX_FLAGS}" CACHE STRING "" FORCE)

# 3) Link flags: libaspect (pre-generated) + librv_monitor (resource dir).
#    --whole-archive forces all objects from both archives to be included
#    regardless of link order (cmake places CMAKE_EXE_LINKER_FLAGS before
#    user objects, so without this the monitor's __rvc_* symbols stay
#    undefined when user.o is the only thing referencing them).
set(CMAKE_EXE_LINKER_FLAGS "-Wl,--whole-archive ${RV_ASPECT_DIR}/libaspect.a ${_RV_RESDIR}/librv_monitor.a -Wl,--no-whole-archive -lpthread -lstdc++ ${CMAKE_EXE_LINKER_FLAGS}" CACHE STRING "" FORCE)

message(STATUS "ConcurrentRV: aspect at ${RV_ASPECT_DIR} (prefix=${_RV_PREFIX}); concurrent=${RV_CONCURRENT} deadlock=${RV_DEADLOCK} datarace=${RV_DATARACE} ikos=${RV_IKOS}")
