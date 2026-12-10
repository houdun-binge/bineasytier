if(NOT DEFINED BINEASYTIER_DAEMON_REPO_URL OR BINEASYTIER_DAEMON_REPO_URL STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_REPO_URL is required")
endif()
# BINEASYTIER_DAEMON_VER 可选：定义且非空时克隆/对齐到指定 tag，否则使用远端默认分支
set(BINEASYTIER_DAEMON_HAS_TAG FALSE)
if(DEFINED BINEASYTIER_DAEMON_VER AND NOT BINEASYTIER_DAEMON_VER STREQUAL "")
    set(BINEASYTIER_DAEMON_HAS_TAG TRUE)
endif()
if(NOT DEFINED BINEASYTIER_DAEMON_SRC_DIR OR BINEASYTIER_DAEMON_SRC_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_SRC_DIR is required")
endif()
if(NOT DEFINED BINEASYTIER_DAEMON_BUILD_DIR OR BINEASYTIER_DAEMON_BUILD_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_BUILD_DIR is required")
endif()

if(NOT DEFINED BINEASYTIER_DAEMON_BUILD_TYPE OR BINEASYTIER_DAEMON_BUILD_TYPE STREQUAL "")
    set(BINEASYTIER_DAEMON_BUILD_TYPE Release)
endif()

find_program(GIT_EXECUTABLE git REQUIRED)

message(STATUS "bineasytier-daemon repository: ${BINEASYTIER_DAEMON_REPO_URL}")
if(BINEASYTIER_DAEMON_HAS_TAG)
    message(STATUS "bineasytier-daemon version (tag): ${BINEASYTIER_DAEMON_VER}")
else()
    message(STATUS "bineasytier-daemon version (branch): remote default branch")
endif()
message(STATUS "bineasytier-daemon source directory: ${BINEASYTIER_DAEMON_SRC_DIR}")

if(NOT EXISTS "${BINEASYTIER_DAEMON_SRC_DIR}/CMakeLists.txt")
    # 克隆源回退链：主源失败（仓库不存在/网络不通）时尝试备用源
    set(clone_urls "${BINEASYTIER_DAEMON_REPO_URL}")
    if(DEFINED BINEASYTIER_DAEMON_FALLBACK_URL
            AND NOT BINEASYTIER_DAEMON_FALLBACK_URL STREQUAL ""
            AND NOT BINEASYTIER_DAEMON_FALLBACK_URL STREQUAL BINEASYTIER_DAEMON_REPO_URL)
        list(APPEND clone_urls "${BINEASYTIER_DAEMON_FALLBACK_URL}")
    endif()
    set(clone_result 1)
    foreach(clone_url IN LISTS clone_urls)
        set(clone_command "${GIT_EXECUTABLE}" clone --depth 1)
        if(BINEASYTIER_DAEMON_HAS_TAG)
            list(APPEND clone_command --branch "${BINEASYTIER_DAEMON_VER}")
        endif()
        list(APPEND clone_command "${clone_url}" "${BINEASYTIER_DAEMON_SRC_DIR}")
        message(STATUS "Cloning bineasytier-daemon from ${clone_url}")
        execute_process(
            COMMAND ${clone_command}
            RESULT_VARIABLE clone_result
        )
        if(clone_result EQUAL 0)
            break()
        endif()
        file(REMOVE_RECURSE "${BINEASYTIER_DAEMON_SRC_DIR}")
        message(WARNING "bineasytier-daemon clone failed from ${clone_url}, trying next source")
    endforeach()
    if(NOT clone_result EQUAL 0)
        message(FATAL_ERROR "Failed to clone bineasytier-daemon from all configured sources")
    endif()
else()
    # 本地已有 checkout 时，确保后续 fetch 使用当前配置的 daemon 仓库，
    # 避免旧 clone 的 origin 继续指向历史仓库地址。
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" remote set-url origin "${BINEASYTIER_DAEMON_REPO_URL}"
        RESULT_VARIABLE origin_result
    )
    if(NOT origin_result EQUAL 0)
        message(WARNING "Failed to update bineasytier-daemon origin URL to ${BINEASYTIER_DAEMON_REPO_URL}")
    endif()

    if(BINEASYTIER_DAEMON_HAS_TAG)
        message(STATUS "bineasytier-daemon source directory already exists, forcing alignment to tag ${BINEASYTIER_DAEMON_VER}")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" fetch --tags --force
            RESULT_VARIABLE fetch_result
        )
        if(NOT fetch_result EQUAL 0)
            # 网络不可达时仍允许使用本地已存在的 tag：tag 一旦发布内容即固定，
            # 离线复用本地 tag 不会改变构建结果，只是跳过“确认远端 tag 未变”这一步。
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" rev-parse --verify --quiet "refs/tags/${BINEASYTIER_DAEMON_VER}"
                RESULT_VARIABLE local_tag_result
                OUTPUT_QUIET
            )
            if(local_tag_result EQUAL 0)
                message(WARNING "Failed to fetch bineasytier-daemon tags from remote, reusing local tag ${BINEASYTIER_DAEMON_VER}")
            else()
                message(FATAL_ERROR "Failed to fetch bineasytier-daemon tags")
            endif()
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" checkout --detach --force "${BINEASYTIER_DAEMON_VER}"
            RESULT_VARIABLE checkout_result
        )
        if(NOT checkout_result EQUAL 0)
            message(FATAL_ERROR "Failed to checkout bineasytier-daemon tag ${BINEASYTIER_DAEMON_VER}")
        endif()
    else()
        message(STATUS "bineasytier-daemon source directory already exists, forcing alignment to remote default branch")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" fetch --force origin
            RESULT_VARIABLE fetch_result
        )
        if(NOT fetch_result EQUAL 0)
            message(FATAL_ERROR "Failed to fetch bineasytier-daemon default branch")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" remote set-head origin -a
            RESULT_VARIABLE set_head_result
        )
        if(NOT set_head_result EQUAL 0)
            message(FATAL_ERROR "Failed to resolve bineasytier-daemon default branch")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINEASYTIER_DAEMON_SRC_DIR}" checkout --detach --force origin/HEAD
            RESULT_VARIABLE checkout_result
        )
        if(NOT checkout_result EQUAL 0)
            message(FATAL_ERROR "Failed to checkout bineasytier-daemon default branch")
        endif()
    endif()
endif()

# 0.1.x 上游 daemon 仍带旧品牌命名；在构建前统一改名。
execute_process(
    COMMAND "${CMAKE_COMMAND}"
            "-DBINEASYTIER_DAEMON_SRC_DIR=${BINEASYTIER_DAEMON_SRC_DIR}"
            -P "${CMAKE_CURRENT_LIST_DIR}/PatchDaemonBranding.cmake"
    RESULT_VARIABLE patch_result
)
if(NOT patch_result EQUAL 0)
    message(FATAL_ERROR "Failed to apply bineasytier-daemon branding patch")
endif()

set(configure_command
    "${CMAKE_COMMAND}"
    -S "${BINEASYTIER_DAEMON_SRC_DIR}"
    -B "${BINEASYTIER_DAEMON_BUILD_DIR}"
    -DCMAKE_BUILD_TYPE=${BINEASYTIER_DAEMON_BUILD_TYPE}
    -DDAEMON_SOCKET_NAME=bineasytier-daemon.sock
)

if(DEFINED BINEASYTIER_DAEMON_GENERATOR AND NOT BINEASYTIER_DAEMON_GENERATOR STREQUAL "")
    list(APPEND configure_command -G "${BINEASYTIER_DAEMON_GENERATOR}")
endif()
if(DEFINED BINEASYTIER_DAEMON_MAKE_PROGRAM AND NOT BINEASYTIER_DAEMON_MAKE_PROGRAM STREQUAL "")
    list(APPEND configure_command -DCMAKE_MAKE_PROGRAM=${BINEASYTIER_DAEMON_MAKE_PROGRAM})
endif()
if(DEFINED BINEASYTIER_DAEMON_C_COMPILER AND NOT BINEASYTIER_DAEMON_C_COMPILER STREQUAL "")
    list(APPEND configure_command -DCMAKE_C_COMPILER=${BINEASYTIER_DAEMON_C_COMPILER})
endif()
if(DEFINED BINEASYTIER_DAEMON_CXX_COMPILER AND NOT BINEASYTIER_DAEMON_CXX_COMPILER STREQUAL "")
    list(APPEND configure_command -DCMAKE_CXX_COMPILER=${BINEASYTIER_DAEMON_CXX_COMPILER})
endif()
if(DEFINED BINEASYTIER_DAEMON_TOOLCHAIN_FILE AND NOT BINEASYTIER_DAEMON_TOOLCHAIN_FILE STREQUAL "")
    list(APPEND configure_command -DCMAKE_TOOLCHAIN_FILE=${BINEASYTIER_DAEMON_TOOLCHAIN_FILE})
endif()

execute_process(
    COMMAND ${configure_command}
    RESULT_VARIABLE configure_result
)
if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR "Failed to configure bineasytier-daemon")
endif()

set(build_command "${CMAKE_COMMAND}" --build "${BINEASYTIER_DAEMON_BUILD_DIR}")
if(DEFINED BINEASYTIER_DAEMON_BUILD_CONFIG AND NOT BINEASYTIER_DAEMON_BUILD_CONFIG STREQUAL "")
    list(APPEND build_command --config "${BINEASYTIER_DAEMON_BUILD_CONFIG}")
endif()

execute_process(
    COMMAND ${build_command}
    RESULT_VARIABLE build_result
)
if(NOT build_result EQUAL 0)
    message(FATAL_ERROR "Failed to build bineasytier-daemon")
endif()

message(STATUS "bineasytier-daemon build completed")
