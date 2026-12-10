function(bineasytier_configure_daemon)
    if(NOT BUILD_WITH_DAEMON)
        message(STATUS "bineasytier-daemon build disabled")
        return()
    endif()

    find_program(GIT_EXECUTABLE git)
    if(NOT GIT_EXECUTABLE)
        message(WARNING "git not found, skipping bineasytier-daemon build. Please place bineasytier-daemon runtime in the output directory manually.")
        return()
    endif()

    if(NOT DEFINED CLONE_DAEMON_FROM OR CLONE_DAEMON_FROM STREQUAL "")
        set(CLONE_DAEMON_FROM "GITHUB")
    endif()

    # bineasytier-daemon 运行时来自独立的上游仓库 et-daemon.asio（外部第三方组件，
    # 不在本仓库内维护）。默认地址指向该上游；自建镜像时用
    # -DBINEASYTIER_DAEMON_REPO_URL=<url> 覆盖，或 -DCLONE_DAEMON_FROM=CNB/GITHUB 切换镜像源。
    set(BINEASYTIER_DAEMON_REPO_URL "" CACHE STRING
        "et-daemon.asio 上游仓库地址（覆盖 CLONE_DAEMON_FROM 的默认镜像）")
    if(BINEASYTIER_DAEMON_REPO_URL AND NOT BINEASYTIER_DAEMON_REPO_URL STREQUAL "")
        set(bineasytier_daemon_repo_url "${BINEASYTIER_DAEMON_REPO_URL}")
        # 显式指定地址时不做镜像回退
        set(bineasytier_daemon_fallback_url "")
    elseif(CLONE_DAEMON_FROM STREQUAL "CNB")
        set(bineasytier_daemon_repo_url "https://cnb.cool/myqfeng/bineasytier/et-daemon.asio")
        set(bineasytier_daemon_fallback_url "https://github.com/houdun-binge/et-daemon.asio.git")
    else()
        set(bineasytier_daemon_repo_url "https://github.com/houdun-binge/et-daemon.asio.git")
        set(bineasytier_daemon_fallback_url "https://cnb.cool/myqfeng/bineasytier/et-daemon.asio")
    endif()
    message(STATUS "bineasytier-daemon clone source: ${CLONE_DAEMON_FROM} -> ${bineasytier_daemon_repo_url}")
    if(bineasytier_daemon_fallback_url)
        message(STATUS "bineasytier-daemon fallback source: ${bineasytier_daemon_fallback_url}")
    endif()

    set(BINEASYTIER_DAEMON_SRC_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio")
    set(BINEASYTIER_DAEMON_BUILD_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio/build")
    set(BINEASYTIER_DAEMON_OUTPUT_DIR "${CMAKE_BINARY_DIR}/et-daemon.asio/build/Output")
    if(WIN32)
        set(BINEASYTIER_DAEMON_BIN_NAME "bineasytier-daemon.exe")
    else()
        set(BINEASYTIER_DAEMON_BIN_NAME "bineasytier-daemon")
    endif()

    if(CMAKE_CONFIGURATION_TYPES)
        set(bineasytier_daemon_build_type Release)
        set(bineasytier_daemon_build_config Release)
    else()
        set(bineasytier_daemon_build_type "${CMAKE_BUILD_TYPE}")
        set(bineasytier_daemon_build_config "${CMAKE_BUILD_TYPE}")
    endif()
    if(bineasytier_daemon_build_type STREQUAL "")
        set(bineasytier_daemon_build_type Release)
    endif()

    set(bineasytier_daemon_build_command
        "${CMAKE_COMMAND}"
        "-DBINEASYTIER_DAEMON_REPO_URL=${bineasytier_daemon_repo_url}"
        "-DBINEASYTIER_DAEMON_FALLBACK_URL=${bineasytier_daemon_fallback_url}"
        "-DBINEASYTIER_DAEMON_SRC_DIR=${BINEASYTIER_DAEMON_SRC_DIR}"
        "-DBINEASYTIER_DAEMON_BUILD_DIR=${BINEASYTIER_DAEMON_BUILD_DIR}"
        "-DBINEASYTIER_DAEMON_BUILD_TYPE=${bineasytier_daemon_build_type}"
        "-DBINEASYTIER_DAEMON_BUILD_CONFIG=${bineasytier_daemon_build_config}"
        "-DBINEASYTIER_DAEMON_GENERATOR=${CMAKE_GENERATOR}"
        "-DBINEASYTIER_DAEMON_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DBINEASYTIER_DAEMON_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DBINEASYTIER_DAEMON_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    )
    # BINEASYTIER_DAEMON_VER 未定义时使用远端默认分支
    if(DEFINED BINEASYTIER_DAEMON_VER AND NOT BINEASYTIER_DAEMON_VER STREQUAL "")
        list(APPEND bineasytier_daemon_build_command "-DBINEASYTIER_DAEMON_VER=${BINEASYTIER_DAEMON_VER}")
    endif()
    if(DEFINED CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_TOOLCHAIN_FILE STREQUAL "")
        list(APPEND bineasytier_daemon_build_command "-DBINEASYTIER_DAEMON_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    list(APPEND bineasytier_daemon_build_command -P "${CMAKE_SOURCE_DIR}/cmake/scripts/BuildDaemon.cmake")

    message(STATUS "Building bineasytier-daemon runtime during configure")
    execute_process(
        COMMAND ${bineasytier_daemon_build_command}
        RESULT_VARIABLE bineasytier_daemon_build_result
    )
    if(NOT bineasytier_daemon_build_result EQUAL 0)
        message(FATAL_ERROR "Failed to build bineasytier-daemon runtime")
    endif()

    message(STATUS "Collecting bineasytier-daemon runtime into output directory during configure")
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
                -DBINEASYTIER_DAEMON_OUTPUT_DIR=${BINEASYTIER_DAEMON_OUTPUT_DIR}
                -DBINEASYTIER_OUTPUT_DIR=${BINEASYTIER_OUTPUT_DIR}
                -DBINEASYTIER_DAEMON_BIN_NAME=${BINEASYTIER_DAEMON_BIN_NAME}
                -P "${CMAKE_SOURCE_DIR}/cmake/scripts/CollectDaemon.cmake"
        RESULT_VARIABLE bineasytier_daemon_collect_result
    )
    if(NOT bineasytier_daemon_collect_result EQUAL 0)
        message(FATAL_ERROR "Failed to collect bineasytier-daemon runtime")
    endif()
endfunction()

function(bineasytier_attach_daemon_to_app target_name)
    # bineasytier-daemon is prepared during CMake configure, not as an app build dependency.
endfunction()
