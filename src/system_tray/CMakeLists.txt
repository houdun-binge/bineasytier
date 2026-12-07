# 托盘：通知总线 + 状态派生 + Qt 托盘壳。
# 业务层只依赖 TrayMessageBus 的发送函数，不直接接触 QSystemTrayIcon。
add_bineasytier_library(bineasytier_system_tray
    SystemTrayManager.cpp
    SystemTrayManager.h
    TrayMenuController.cpp
    TrayMenuController.h
    TrayMessageBus.cpp
    TrayMessageBus.h
    TrayMessageTap.h
    TrayMessageTypes.h
    TrayStatusDescriptor.cpp
    TrayStatusDescriptor.h
)
target_link_libraries(bineasytier_system_tray PUBLIC Qt6::Core Qt6::Network Qt6::Widgets bineasytier_daemon_service bineasytier_config bineasytier_log)
