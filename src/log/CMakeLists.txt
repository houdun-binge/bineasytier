add_bineasytier_library(bineasytier_log
    LogBus.cpp
    LogBus.h
    LogRecord.h
    LogTap.h
)
target_link_libraries(bineasytier_log PUBLIC Qt6::Core)
