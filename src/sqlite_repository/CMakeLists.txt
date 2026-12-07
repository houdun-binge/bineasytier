add_bineasytier_library(bineasytier_sqlite_repository
    SqlSupport.cpp
    SqlSupport.h
    DatabaseConnection.cpp
    NetworkConfigRepository.cpp
    FavoriteNodeRepository.cpp
    LogRepository.cpp
    FavoriteNode.h
)
target_link_libraries(bineasytier_sqlite_repository PUBLIC Qt6::Core Qt6::Sql bineasytier_config bineasytier_log)
