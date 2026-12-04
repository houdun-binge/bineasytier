add_binet_library(binet_sqlite_repository
    SqlSupport.cpp
    SqlSupport.h
    DatabaseConnection.cpp
    NetworkConfigRepository.cpp
    FavoriteNodeRepository.cpp
    LogRepository.cpp
    FavoriteNode.h
)
target_link_libraries(binet_sqlite_repository PUBLIC Qt6::Core Qt6::Sql binet_config binet_log)
