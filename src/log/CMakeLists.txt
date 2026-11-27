add_binet_library(binet_log
    LogDispatcher.cpp
    LogDispatcher.h
    LogSink.h
    LogTypes.h
    LogHelper.cpp
    LogHelper.h
)
target_link_libraries(binet_log PUBLIC Qt6::Core)
