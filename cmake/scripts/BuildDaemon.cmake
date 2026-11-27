if(NOT DEFINED BINET_DAEMON_REPO_URL OR BINET_DAEMON_REPO_URL STREQUAL "")
    message(FATAL_ERROR "BINET_DAEMON_REPO_URL is required")
endif()
# BINET_DAEMON_VER 可选：定义且非空时克隆/对齐到指定 tag，否则使用远端默认分支
set(BINET_DAEMON_HAS_TAG FALSE)
if(DEFINED BINET_DAEMON_VER AND NOT BINET_DAEMON_VER STREQUAL "")
    set(BINET_DAEMON_HAS_TAG TRUE)
endif()
if(NOT DEFINED BINET_DAEMON_SRC_DIR OR BINET_DAEMON_SRC_DIR STREQUAL "")
    message(FATAL_ERROR "BINET_DAEMON_SRC_DIR is required")
endif()
if(NOT DEFINED BINET_DAEMON_BUILD_DIR OR BINET_DAEMON_BUILD_DIR STREQUAL "")
    message(FATAL_ERROR "BINET_DAEMON_BUILD_DIR is required")
endif()

if(NOT DEFINED BINET_DAEMON_BUILD_TYPE OR BINET_DAEMON_BUILD_TYPE STREQUAL "")
    set(BINET_DAEMON_BUILD_TYPE Release)
endif()

find_program(GIT_EXECUTABLE git REQUIRED)

message(STATUS "binet-daemon repository: ${BINET_DAEMON_REPO_URL}")
if(BINET_DAEMON_HAS_TAG)
    message(STATUS "binet-daemon version (tag): ${BINET_DAEMON_VER}")
else()
    message(STATUS "binet-daemon version (branch): remote default branch")
endif()
message(STATUS "binet-daemon source directory: ${BINET_DAEMON_SRC_DIR}")

if(NOT EXISTS "${BINET_DAEMON_SRC_DIR}/CMakeLists.txt")
    set(clone_command "${GIT_EXECUTABLE}" clone --depth 1)
    if(BINET_DAEMON_HAS_TAG)
        list(APPEND clone_command --branch "${BINET_DAEMON_VER}")
    endif()
    list(APPEND clone_command "${BINET_DAEMON_REPO_URL}" "${BINET_DAEMON_SRC_DIR}")
    execute_process(
        COMMAND ${clone_command}
        RESULT_VARIABLE clone_result
    )
    if(NOT clone_result EQUAL 0)
        message(FATAL_ERROR "Failed to clone binet-daemon")
    endif()
else()
    if(BINET_DAEMON_HAS_TAG)
        message(STATUS "binet-daemon source directory already exists, forcing alignment to tag ${BINET_DAEMON_VER}")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINET_DAEMON_SRC_DIR}" fetch --tags --force
            RESULT_VARIABLE fetch_result
        )
        if(NOT fetch_result EQUAL 0)
            message(FATAL_ERROR "Failed to fetch binet-daemon tags")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINET_DAEMON_SRC_DIR}" checkout --detach --force "${BINET_DAEMON_VER}"
            RESULT_VARIABLE checkout_result
        )
        if(NOT checkout_result EQUAL 0)
            message(FATAL_ERROR "Failed to checkout binet-daemon tag ${BINET_DAEMON_VER}")
        endif()
    else()
        message(STATUS "binet-daemon source directory already exists, forcing alignment to remote default branch")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINET_DAEMON_SRC_DIR}" fetch --force origin
            RESULT_VARIABLE fetch_result
        )
        if(NOT fetch_result EQUAL 0)
            message(FATAL_ERROR "Failed to fetch binet-daemon default branch")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINET_DAEMON_SRC_DIR}" remote set-head origin -a
            RESULT_VARIABLE set_head_result
        )
        if(NOT set_head_result EQUAL 0)
            message(FATAL_ERROR "Failed to resolve binet-daemon default branch")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${BINET_DAEMON_SRC_DIR}" checkout --detach --force origin/HEAD
            RESULT_VARIABLE checkout_result
        )
        if(NOT checkout_result EQUAL 0)
            message(FATAL_ERROR "Failed to checkout binet-daemon default branch")
        endif()
    endif()
endif()

set(configure_command
    "${CMAKE_COMMAND}"
    -S "${BINET_DAEMON_SRC_DIR}"
    -B "${BINET_DAEMON_BUILD_DIR}"
    -DCMAKE_BUILD_TYPE=${BINET_DAEMON_BUILD_TYPE}
    -DDAEMON_SOCKET_NAME=binet-daemon.sock
)

if(DEFINED BINET_DAEMON_GENERATOR AND NOT BINET_DAEMON_GENERATOR STREQUAL "")
    list(APPEND configure_command -G "${BINET_DAEMON_GENERATOR}")
endif()
if(DEFINED BINET_DAEMON_MAKE_PROGRAM AND NOT BINET_DAEMON_MAKE_PROGRAM STREQUAL "")
    list(APPEND configure_command -DCMAKE_MAKE_PROGRAM=${BINET_DAEMON_MAKE_PROGRAM})
endif()
if(DEFINED BINET_DAEMON_C_COMPILER AND NOT BINET_DAEMON_C_COMPILER STREQUAL "")
    list(APPEND configure_command -DCMAKE_C_COMPILER=${BINET_DAEMON_C_COMPILER})
endif()
if(DEFINED BINET_DAEMON_CXX_COMPILER AND NOT BINET_DAEMON_CXX_COMPILER STREQUAL "")
    list(APPEND configure_command -DCMAKE_CXX_COMPILER=${BINET_DAEMON_CXX_COMPILER})
endif()
if(DEFINED BINET_DAEMON_TOOLCHAIN_FILE AND NOT BINET_DAEMON_TOOLCHAIN_FILE STREQUAL "")
    list(APPEND configure_command -DCMAKE_TOOLCHAIN_FILE=${BINET_DAEMON_TOOLCHAIN_FILE})
endif()

execute_process(
    COMMAND ${configure_command}
    RESULT_VARIABLE configure_result
)
if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR "Failed to configure binet-daemon")
endif()

set(build_command "${CMAKE_COMMAND}" --build "${BINET_DAEMON_BUILD_DIR}")
if(DEFINED BINET_DAEMON_BUILD_CONFIG AND NOT BINET_DAEMON_BUILD_CONFIG STREQUAL "")
    list(APPEND build_command --config "${BINET_DAEMON_BUILD_CONFIG}")
endif()

execute_process(
    COMMAND ${build_command}
    RESULT_VARIABLE build_result
)
if(NOT build_result EQUAL 0)
    message(FATAL_ERROR "Failed to build binet-daemon")
endif()

message(STATUS "binet-daemon build completed")
