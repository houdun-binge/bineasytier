# 托盘：通知总线 + 状态派生 + 平台托盘后端。
# 业务层只依赖 TrayMessageBus 的发送函数，不直接接触托盘实现。
set(BINEASYTIER_TRAY_BACKEND_SOURCES "")
if(WIN32)
    # Windows 直连 Shell_NotifyIcon，避免为托盘图标拖入 Qt Widgets
    list(APPEND BINEASYTIER_TRAY_BACKEND_SOURCES TrayIconBackend_win32.cpp)
else()
    list(APPEND BINEASYTIER_TRAY_BACKEND_SOURCES TrayIconBackend_qt.cpp)
endif()

add_bineasytier_library(bineasytier_system_tray
    SystemTrayManager.cpp
    SystemTrayManager.h
    TrayIconBackend.h
    TrayMenuController.cpp
    TrayMenuController.h
    TrayMessageBus.cpp
    TrayMessageBus.h
    TrayMessageTap.h
    TrayMessageTypes.h
    TrayStatusDescriptor.cpp
    TrayStatusDescriptor.h
    ${BINEASYTIER_TRAY_BACKEND_SOURCES}
)
target_link_libraries(bineasytier_system_tray PUBLIC Qt6::Core Qt6::Network Qt6::Gui bineasytier_daemon_service bineasytier_config bineasytier_log)

if(WIN32)
    # Shell_NotifyIcon 在 shell32；HICON 构造走 gdi32/user32
    target_link_libraries(bineasytier_system_tray PUBLIC shell32 user32 gdi32)
else()
    # 非 Windows 仍用 QSystemTrayIcon，属 Qt Widgets
    target_link_libraries(bineasytier_system_tray PUBLIC Qt6::Widgets)
endif()
