function(binet_configure_daemon)
    if(NOT BUILD_WITH_DAEMON)
        message(STATUS "binet-daemon build disabled")
        return()
    endif()

    find_program(GIT_EXECUTABLE git)
    if(NOT GIT_EXECUTABLE)
        message(WARNING "git not found, skipping binet-daemon build. Please place binet-daemon runtime in the output directory manually.")
        return()
    endif()

    if(NOT DEFINED CLONE_DAEMON_FROM OR CLONE_DAEMON_FROM STREQUAL "")
        set(CLONE_DAEMON_FROM "GITHUB")
    endif()

    # binet-daemon 运行时来自独立的上游仓库 et-daemon.asio（外部第三方组件，
    # 不在本仓库内维护）。默认地址指向该上游；自建镜像时用
    # -DBINET_DAEMON_REPO_URL=<url> 覆盖，或 -DCLONE_DAEMON_FROM=CNB/GITHUB 切换镜像源。
    set(BINET_DAEMON_REPO_URL "" CACHE STRING
        "et-daemon.asio 上游仓库地址（覆盖 CLONE_DAEMON_FROM 的默认镜像）")
    if(BINET_DAEMON_REPO_URL AND NOT BINET_DAEMON_REPO_URL STREQUAL "")
        set(binet_daemon_repo_url "${BINET_DAEMON_REPO_URL}")
    elseif(CLONE_DAEMON_FROM STREQUAL "CNB")
        set(binet_daemon_repo_url "https://cnb.cool/myqfeng/qteasytier/et-daemon.asio")
    else()
        set(binet_daemon_repo_url "https://github.com/qteasytier/et-daemon.asio.git")
    endif()
    message(STATUS "binet-daemon clone source: ${CLONE_DAEMON_FROM} -> ${binet_daemon_repo_url}")

    set(BINET_DAEMON_SRC_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio")
    set(BINET_DAEMON_BUILD_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio/build")
    set(BINET_DAEMON_OUTPUT_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio/build/Output")
    if(WIN32)
        set(BINET_DAEMON_BIN_NAME "binet-daemon.exe")
    else()
        set(BINET_DAEMON_BIN_NAME "binet-daemon")
    endif()

    if(CMAKE_CONFIGURATION_TYPES)
        set(binet_daemon_build_type Release)
        set(binet_daemon_build_config Release)
    else()
        set(binet_daemon_build_type "${CMAKE_BUILD_TYPE}")
        set(binet_daemon_build_config "${CMAKE_BUILD_TYPE}")
    endif()
    if(binet_daemon_build_type STREQUAL "")
        set(binet_daemon_build_type Release)
    endif()

    set(binet_daemon_build_command
        "${CMAKE_COMMAND}"
        "-DBINET_DAEMON_REPO_URL=${binet_daemon_repo_url}"
        "-DBINET_DAEMON_SRC_DIR=${BINET_DAEMON_SRC_DIR}"
        "-DBINET_DAEMON_BUILD_DIR=${BINET_DAEMON_BUILD_DIR}"
        "-DBINET_DAEMON_BUILD_TYPE=${binet_daemon_build_type}"
        "-DBINET_DAEMON_BUILD_CONFIG=${binet_daemon_build_config}"
        "-DBINET_DAEMON_GENERATOR=${CMAKE_GENERATOR}"
        "-DBINET_DAEMON_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DBINET_DAEMON_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DBINET_DAEMON_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    )
    # BINET_DAEMON_VER 未定义时使用远端默认分支
    if(DEFINED BINET_DAEMON_VER AND NOT BINET_DAEMON_VER STREQUAL "")
        list(APPEND binet_daemon_build_command "-DBINET_DAEMON_VER=${BINET_DAEMON_VER}")
    endif()
    if(DEFINED CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_TOOLCHAIN_FILE STREQUAL "")
        list(APPEND binet_daemon_build_command "-DBINET_DAEMON_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    list(APPEND binet_daemon_build_command -P "${CMAKE_SOURCE_DIR}/cmake/scripts/BuildDaemon.cmake")

    message(STATUS "Building binet-daemon runtime during configure")
    execute_process(
        COMMAND ${binet_daemon_build_command}
        RESULT_VARIABLE binet_daemon_build_result
    )
    if(NOT binet_daemon_build_result EQUAL 0)
        message(FATAL_ERROR "Failed to build binet-daemon runtime")
    endif()

    message(STATUS "Collecting binet-daemon runtime into output directory during configure")
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
                -DBINET_DAEMON_OUTPUT_DIR=${BINET_DAEMON_OUTPUT_DIR}
                -DBINET_OUTPUT_DIR=${BINET_OUTPUT_DIR}
                -DBINET_DAEMON_BIN_NAME=${BINET_DAEMON_BIN_NAME}
                -P "${CMAKE_SOURCE_DIR}/cmake/scripts/CollectDaemon.cmake"
        RESULT_VARIABLE binet_daemon_collect_result
    )
    if(NOT binet_daemon_collect_result EQUAL 0)
        message(FATAL_ERROR "Failed to collect binet-daemon runtime")
    endif()
endfunction()

function(binet_attach_daemon_to_app target_name)
    # binet-daemon is prepared during CMake configure, not as an app build dependency.
endfunction()
