add_bineasytier_library(bineasytier_daemon_service
    DaemonApi.cpp
    DaemonApi.h
    DaemonClient.cpp
    DaemonClient.h
    DaemonError.cpp
    DaemonError.h
    FrameProtocol.cpp
    FrameProtocol.h
    IpcMessage.cpp
    IpcMessage.h
)
target_link_libraries(bineasytier_daemon_service PUBLIC Qt6::Core Qt6::Network bineasytier_log)
