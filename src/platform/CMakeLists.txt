add_binet_library(binet_platform
    AutoStartHelper.cpp
    AutoStartHelper.h
    DaemonRegisterHelper.cpp
    DaemonRegisterHelper.h
    FontHelper.cpp
    FontHelper.h
)
target_link_libraries(binet_platform PUBLIC Qt6::Core Qt6::Network Qt6::Widgets binet_log)

if(WIN32)
    target_link_libraries(binet_platform PUBLIC shell32)
endif()
