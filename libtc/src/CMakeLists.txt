set(STDTC_SOURCES
  trustc_safety/trustc_safety.tc
  net/net.tc
  string/string.tc
  hash/sip.tc
  raw_table/raw_table.tc
)

set(STDTC_INCLUDES
  trustc_safety
  io
  raw_vec
  vec
  slice
  string
  list
  hash
  map
  net
  option
  raw_table
  result
  rc
  cell
  sync
  arc
  thread
)

set(STDTC_HEADERS
  trustc_safety/trustc_safety.th
  io/print.th
  vec/vec.th
  raw_vec/raw_vec.th
  string/string.th
  list/list.th
  hash/sip.th
  map/hash_map.th
  net/net.th
  option/option.th
  raw_table/raw_table.th
  result/result.th
  rc/rc.th
  slice/slice.th
  cell/cell.th
  sync/tsa.th
  sync/sys_mutex.th
  sync/mutex.th
  sync/atomic.th
  sync/rwlock.th
  sync/send_sync.th
  sync/spinlock.th
  arc/arc.th
  thread/thread.th
)

if(ENABLE_TC_LIB_FUTURE)
  list(APPEND STDTC_SOURCES scheduler/scheduler.tc)
  list(APPEND STDTC_HEADERS
    scheduler/queue.th
    scheduler/scheduler.th
  )
  list(APPEND STDTC_INCLUDES scheduler)
endif()

add_library(stdtc STATIC ${STDTC_SOURCES})


# Do not optimize, otherwise there will be missing symbols in std
target_compile_options(stdtc PRIVATE -O0)


add_library(TrustC::stdtc ALIAS stdtc)
target_link_libraries(stdtc PUBLIC Threads::Threads)
target_include_directories(stdtc PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/libtc>)
# Keep existing short header names and nested includes working without copying
# headers into a second, flat installation tree.
foreach(dir IN LISTS STDTC_INCLUDES)
  target_include_directories(stdtc PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/${dir}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/libtc/${dir}>)
endforeach()
install(TARGETS stdtc EXPORT LibTCTargets
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
foreach(header IN LISTS STDTC_HEADERS)
  get_filename_component(header_dir "${header}" DIRECTORY)
  install(FILES "${header}"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/libtc/${header_dir}")
endforeach()

set(LIBTC_PC_INCLUDES "-I\${includedir}/libtc")
foreach(dir IN LISTS STDTC_INCLUDES)
  string(APPEND LIBTC_PC_INCLUDES " -I\${includedir}/libtc/${dir}")
endforeach()
set(LIBTC_PC_INCLUDES "${LIBTC_PC_INCLUDES}" PARENT_SCOPE)
