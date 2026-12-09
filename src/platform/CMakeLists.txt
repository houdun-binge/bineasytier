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
    DownloadProgress.h
    FontHelper.cpp
    FontHelper.h
    MessagePrompt.h
    ProcessRunner.cpp
    ProcessRunner.h
)

if(WIN32)
    # Windows 下提示框与进度窗改用系统原生实现（TaskDialog / IProgressDialog），
    # 不再引入 Qt Widgets
    list(APPEND BINEASYTIER_PLATFORM_SOURCES
        AutoStartBackend_win.cpp
        DaemonBackend_win.cpp
        DownloadProgress_win.cpp
        MessagePrompt_win.cpp
    )
elseif(UNIX AND NOT APPLE)
    list(APPEND BINEASYTIER_PLATFORM_SOURCES
        AutoStartBackend_linux.cpp
        DaemonBackend_linux.cpp
        DownloadProgress_qt.cpp
        MessagePrompt.cpp
        SystemdUnit.cpp
        SystemdUnit.h
    )
else()
    list(APPEND BINEASYTIER_PLATFORM_SOURCES
        DownloadProgress_qt.cpp
        MessagePrompt.cpp
        PlatformBackends_null.cpp
    )
endif()

add_bineasytier_library(bineasytier_platform ${BINEASYTIER_PLATFORM_SOURCES})
target_link_libraries(bineasytier_platform PUBLIC Qt6::Core Qt6::Gui Qt6::Network bineasytier_log)

if(WIN32)
    # shell32: ShellExecute 等; comctl32: TaskDialog; ole32/oleaut32/uuid: IProgressDialog
    # 不再链接 comctl32 导入库：TaskDialog 走运行时 GetProcAddress，
    # 避免无 v6 清单的进程在加载期因缺入口点而 0xc0000139
    target_link_libraries(bineasytier_platform PUBLIC shell32 user32 ole32 oleaut32 uuid)
else()
    # 非 Windows 仍走 Qt Widgets 的 QMessageBox / QProgressDialog
    target_link_libraries(bineasytier_platform PUBLIC Qt6::Widgets)
endif()
