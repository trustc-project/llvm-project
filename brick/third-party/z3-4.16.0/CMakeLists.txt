set(Z3_PACKAGE_DIR ${CMAKE_CURRENT_LIST_DIR})
set(Z3_ARCHIVE_NAME "Z3.zip")
if (NOT EXISTS "${Z3_PACKAGE_DIR}/include" OR NOT EXISTS
        "${Z3_PACKAGE_DIR}/bin")
    message(STATUS "Z3 package does not exist in ${Z3_PACKAGE_DIR}")
    message(STATUS "Downloading Z3 package from the default URL")
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        file(
                DOWNLOAD
                "https://box.nju.edu.cn/d/f046c754dc8d4368917c/files/?p=%2Fthird-party%2Fz3%2Fz3_4.16.0-linux-x86_64.zip&dl=1"
                ${Z3_PACKAGE_DIR}/${Z3_ARCHIVE_NAME})
    elseif (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        file(
                DOWNLOAD
                "https://box.nju.edu.cn/d/f046c754dc8d4368917c/files/?p=%2Fthird-party%2Fz3%2Fz3_4.16.0-macos-aarch64.zip&dl=1"
                ${Z3_PACKAGE_DIR}/${Z3_ARCHIVE_NAME})
    else ()
        message(FATAL_ERROR "Z3 package was not found for ${CMAKE_SYSTEM_NAME}")
    endif ()
    message(STATUS "Extracting Z3")
    execute_process(COMMAND unzip -q ${Z3_PACKAGE_DIR}/${Z3_ARCHIVE_NAME} -d
            ${Z3_PACKAGE_DIR})
    # execute_process(COMMAND rm ${Z3_PACKAGE_DIR}/${Z3_ARCHIVE_NAME})
endif ()

# set(Z3_DIR ${Z3_PACKAGE_DIR}/cmake CACHE STRING "")
add_library(brick::z3 STATIC IMPORTED GLOBAL)
set_target_properties(brick::z3 PROPERTIES
        IMPORTED_LOCATION "${Z3_PACKAGE_DIR}/bin/libz3.a"
        INTERFACE_INCLUDE_DIRECTORIES "${Z3_PACKAGE_DIR}/include"
)
