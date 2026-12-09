add_bineasytier_library(bineasytier_appsupport
    AppLaunchManager.cpp
    AppLaunchManager.h
    AppServices.cpp
    AppServices.h
    ClipboardConfigWatcher.cpp
    ClipboardConfigWatcher.h
    ExitPromptPolicy.cpp
    ExitPromptPolicy.h
    LanguageController.cpp
    LanguageController.h
    LanguageCatalog.cpp
    LanguageCatalog.h
    TranslatorInstaller.cpp
    TranslatorInstaller.h
    QmlSingletonRegistrar.cpp
    QmlSingletonRegistrar.h
    QrCodeImageProvider.cpp
    QrCodeImageProvider.h
)
target_link_libraries(bineasytier_appsupport PRIVATE Qt6::Core Qt6::Quick bineasytier_appcore)
target_link_libraries(bineasytier_appsupport PRIVATE bineasytier_system_tray bineasytier_qrcodegen)
