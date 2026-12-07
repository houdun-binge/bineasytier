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

# 将上游产物的旧二进制名统一重命名为 BINEASYTIER_DAEMON_BIN_NAME（品牌统一）。
# 不写死上游旧名：只匹配输出目录中「以 daemon 结尾」的可执行文件，跳过目标名自身。
#
# 目标名已存在时不能直接 RENAME：Windows 下 daemon 服务常从输出目录运行该 exe，
# 文件被占用会让 RENAME 以「拒绝访问」失败，进而让整次 configure 失败
# （改一行 CMakeLists 就无法编译，属于环境性阻塞）。这里按内容判等：
# 内容相同视为旧名重复，直接清理；内容不同说明目标是被占用的旧版本，保留上游产物并告警。
file(GLOB bineasytier_daemon_upstream_bins
    "${BINEASYTIER_OUTPUT_DIR}/*daemon.exe"
    "${BINEASYTIER_OUTPUT_DIR}/*daemon"
)
set(bineasytier_daemon_target "${BINEASYTIER_OUTPUT_DIR}/${BINEASYTIER_DAEMON_BIN_NAME}")
foreach(upstream_bin IN LISTS bineasytier_daemon_upstream_bins)
    get_filename_component(upstream_name "${upstream_bin}" NAME)
    if(upstream_name STREQUAL BINEASYTIER_DAEMON_BIN_NAME)
        continue()
    endif()
    if(NOT EXISTS "${bineasytier_daemon_target}")
        file(RENAME "${upstream_bin}" "${bineasytier_daemon_target}")
        message(STATUS "Renamed ${upstream_name} -> ${BINEASYTIER_DAEMON_BIN_NAME}")
        continue()
    endif()
    file(SHA256 "${upstream_bin}" bineasytier_daemon_src_hash)
    file(SHA256 "${bineasytier_daemon_target}" bineasytier_daemon_dst_hash)
    if(bineasytier_daemon_src_hash STREQUAL bineasytier_daemon_dst_hash)
        file(REMOVE "${upstream_bin}")
        message(STATUS "Removed legacy duplicate ${upstream_name}")
    else()
        message(WARNING
            "Legacy daemon binary ${upstream_name} could not be renamed to "
            "${BINEASYTIER_DAEMON_BIN_NAME}: the target already exists and is probably held by the "
            "running bineasytier-daemon service. Keeping ${upstream_name}; stop the service "
            "(`bineasytier-daemon.exe --stop`, needs admin) and reconfigure to replace it.")
    endif()
endforeach()

# 存在性检查放在重命名之后：上游子工程仍以旧名产出可执行文件，
# 收集完成后目标名是否存在才是「收集成功」的判据。放在重命名之前检查，
# 每次 configure 都会因「目标名还没有」而告警，看起来像 daemon 丢了。
if(NOT EXISTS "${bineasytier_daemon_target}")
    message(WARNING
        "bineasytier-daemon runtime is missing: neither ${BINEASYTIER_DAEMON_BIN_NAME} nor a legacy "
        "daemon binary was found in ${BINEASYTIER_OUTPUT_DIR} (collected from "
        "${BINEASYTIER_DAEMON_OUTPUT_DIR}). The app cannot start a VPN instance without it.")
endif()

message(STATUS "bineasytier-daemon runtime collection completed")
