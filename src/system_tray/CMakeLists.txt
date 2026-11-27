add_binet_library(binet_system_tray
    TrayMessageDispatcher.cpp
    TrayMessageDispatcher.h
    TrayMessageHelper.cpp
    TrayMessageHelper.h
    TrayMessageSink.h
    TrayMessageTypes.h
    SystemTrayManager.cpp
    SystemTrayManager.h
)
target_link_libraries(binet_system_tray PUBLIC Qt6::Core Qt6::Network Qt6::Widgets binet_daemon_service binet_config binet_log)
