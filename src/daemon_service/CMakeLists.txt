add_binet_library(binet_daemon_service
    IpcMessage.cpp
    FrameProtocol.cpp
    DaemonClient.cpp
    DaemonApi.cpp
    DaemonApi.h
)
target_link_libraries(binet_daemon_service PUBLIC Qt6::Core Qt6::Network binet_log)
