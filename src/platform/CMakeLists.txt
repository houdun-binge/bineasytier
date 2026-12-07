# 平台适配层：对外门面 + 按平台选择的实现单元。
# 每个后端只在其对应平台参与编译，调用方因此不必再写 #if 分支。
set(BINEASYTIER_PLATFORM_SOURCES
    AutoStartBackend.h
    AutoStartHelper.cpp
    AutoStartHelper.h
    DaemonBackend.h
    DaemonRegisterHelper.cpp
    DaemonRegisterHelper.h
    DaemonServicePrompt.cpp
    DaemonServicePrompt.h
    DaemonServiceBootstrapper.cpp
    DaemonServiceBootstrapper.h
    FontHelper.cpp
    FontHelper.h
    MessagePrompt.cpp
    MessagePrompt.h
    ProcessRunner.cpp
    ProcessRunner.h
)

if(WIN32)
    list(APPEND BINEASYTIER_PLATFORM_SOURCES
        AutoStartBackend_win.cpp
        DaemonBackend_win.cpp
    )
elseif(UNIX AND NOT APPLE)
    list(APPEND BINEASYTIER_PLATFORM_SOURCES
        AutoStartBackend_linux.cpp
        DaemonBackend_linux.cpp
        SystemdUnit.cpp
        SystemdUnit.h
    )
else()
    list(APPEND BINEASYTIER_PLATFORM_SOURCES PlatformBackends_null.cpp)
endif()

add_bineasytier_library(bineasytier_platform ${BINEASYTIER_PLATFORM_SOURCES})
target_link_libraries(bineasytier_platform PUBLIC Qt6::Core Qt6::Network Qt6::Widgets bineasytier_log)

if(WIN32)
    target_link_libraries(bineasytier_platform PUBLIC shell32)
endif()
