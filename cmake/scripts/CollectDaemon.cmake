if(NOT DEFINED BINEASYTIER_DAEMON_OUTPUT_DIR OR BINEASYTIER_DAEMON_OUTPUT_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_OUTPUT_DIR is required")
endif()
if(NOT DEFINED BINEASYTIER_OUTPUT_DIR OR BINEASYTIER_OUTPUT_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_OUTPUT_DIR is required")
endif()
if(NOT DEFINED BINEASYTIER_DAEMON_BIN_NAME OR BINEASYTIER_DAEMON_BIN_NAME STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_BIN_NAME is required")
endif()

file(MAKE_DIRECTORY "${BINEASYTIER_OUTPUT_DIR}")

set(daemon_binary "${BINEASYTIER_DAEMON_OUTPUT_DIR}/${BINEASYTIER_DAEMON_BIN_NAME}")
if(NOT EXISTS "${daemon_binary}")
    message(WARNING "bineasytier-daemon binary not found: ${daemon_binary}")
endif()

file(GLOB daemon_outputs "${BINEASYTIER_DAEMON_OUTPUT_DIR}/*")

foreach(daemon_output IN LISTS daemon_outputs)
    if(IS_DIRECTORY "${daemon_output}")
        continue()
    endif()

    get_filename_component(daemon_output_name "${daemon_output}" NAME)
    get_filename_component(daemon_output_ext "${daemon_output}" EXT)
    string(TOLOWER "${daemon_output_ext}" daemon_output_ext_lower)

    if(daemon_output_name MATCHES "^tst")
        continue()
    endif()
    if(daemon_output_ext_lower STREQUAL ".a" OR daemon_output_ext_lower STREQUAL ".lib")
        continue()
    endif()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${daemon_output}" "${BINEASYTIER_OUTPUT_DIR}"
        RESULT_VARIABLE copy_output_result
    )
    if(NOT copy_output_result EQUAL 0)
        message(FATAL_ERROR "Failed to copy daemon output: ${daemon_output}")
    endif()
    message(STATUS "Copied ${daemon_output_name}")
endforeach()

# 将上游产物 qtet-daemon 统一重命名为 BINEASYTIER_DAEMON_BIN_NAME（品牌统一）
foreach(legacy_name qtet-daemon.exe qtet-daemon)
    set(legacy_path "${BINEASYTIER_OUTPUT_DIR}/${legacy_name}")
    if(EXISTS "${legacy_path}")
        file(RENAME "${legacy_path}" "${BINEASYTIER_OUTPUT_DIR}/${BINEASYTIER_DAEMON_BIN_NAME}")
        message(STATUS "Renamed ${legacy_name} -> ${BINEASYTIER_DAEMON_BIN_NAME}")
    endif()
endforeach()

message(STATUS "bineasytier-daemon runtime collection completed")
