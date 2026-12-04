add_binet_library(binet_log
    LogBus.cpp
    LogBus.h
    LogRecord.h
    LogTap.h
)
target_link_libraries(binet_log PUBLIC Qt6::Core)
