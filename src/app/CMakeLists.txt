add_binet_library(binet_appsupport
    AppLaunchManager.cpp
    AppLaunchManager.h
    AppServices.cpp
    AppServices.h
    ExitPromptPolicy.cpp
    ExitPromptPolicy.h
    LanguageController.cpp
    LanguageController.h
    QmlSingletonRegistrar.cpp
    QmlSingletonRegistrar.h
)
target_link_libraries(binet_appsupport PRIVATE Qt6::Core Qt6::Quick binet_appcore)
target_link_libraries(binet_appsupport PRIVATE binet_system_tray)
