cmake_minimum_required(VERSION 3.16)

project(BinEasyTier VERSION 1.2.6 LANGUAGES CXX)
# 版本默认为 CACHE 项，而不是普通 set()：普通 set() 会在当前作用域遮蔽 -D 传入的缓存变量，
# 表现为 CMakeCache.txt 里显示你传入的值、实际编译却始终用这里的默认值。
# 因此默认值必须写成 if(NOT DEFINED ...) + set(... CACHE ...)，让 -D 优先。
#
# EASYTIER_FFI_VER：EasyTier FFI 版本，写进 AppVersion.h 的 BINEASYTIER_VERSION；空值无意义，回落默认。
# BINEASYTIER_DAEMON_VER：bineasytier-daemon 钉住的 tag。传空（-DBINEASYTIER_DAEMON_VER=）即解钉，
#   由 cmake/scripts/BuildDaemon.cmake 走远端默认分支（git clone --depth 1 / 对齐 origin/HEAD）。
if(NOT DEFINED EASYTIER_FFI_VER)
    set(EASYTIER_FFI_VER "2.6.4" CACHE STRING "EasyTier FFI 版本，写入 AppVersion.h 的 BINEASYTIER_VERSION")
endif()
if(EASYTIER_FFI_VER STREQUAL "")
    set(EASYTIER_FFI_VER "2.6.4")
endif()
if(NOT DEFINED BINEASYTIER_DAEMON_VER)
    set(BINEASYTIER_DAEMON_VER "0.1.1" CACHE STRING "bineasytier-daemon 钉住的 tag；留空表示跟随远端默认分支")
endif()

# 向 C++ 侧暴露版本号
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app/AppVersion.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/AppVersion.h
    @ONLY
)

set(BINEASYTIER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/Output")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${BINEASYTIER_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${BINEASYTIER_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${BINEASYTIER_OUTPUT_DIR}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# 构建后端的可选参数
option(BUILD_WITH_DAEMON "Build and collect bineasytier-daemon runtime" ON)
# bineasytier-daemon 克隆来源：可选GITHUB和CNB，默认 GITHUB（CNB 流水线显式传 CNB）
set(CLONE_DAEMON_FROM "GITHUB" CACHE STRING "Clone bineasytier-daemon from GITHUB or CNB")
set_property(CACHE CLONE_DAEMON_FROM PROPERTY STRINGS GITHUB CNB)

# DDE 桌面适配开关：开启后构建基于 DDE（Deepin v25）的前端页面
option(BUILD_WITH_DDE "构建基于 DDE 的前端页面" OFF)
option(BUILD_WITH_DDE_TRAY_PLUGIN "构建 DDE 托盘网络状态插件" OFF)

include(cmake/BinEasyTierDaemon.cmake)

# 注意不要求 QuickEffects（QtQuick.Effects/MultiEffect）：仓库 src/ 零使用，
# SWB 库的 SwbProgressBar 已打补丁移除该依赖（见 ThirdParty/SWB-QML-UI/PATCHES.md）；
# 且 aqt 默认归档（CNB linux 镜像 / install-qt-action）与 deepin crimson 源的
# Qt 6.8 均不含 Qt6QuickEffects 开发配置。
find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Sql
    Network
    Test
    Quick
    QuickControls2
    Widgets
    Concurrent
    Svg
    QuickDialogs2
    LinguistTools
)

if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

# 指定（例如 -DCMAKE_PREFIX_PATH=/path/to/openssl-3.5.7），默认静态链接 libcrypto.a。
set(OPENSSL_USE_STATIC_LIBS TRUE CACHE BOOL "优先使用静态 OpenSSL 库")
find_package(OpenSSL REQUIRED)

# MinGW + 静态 OpenSSL：libcrypto 的随机源依赖 BCryptGenRandom，
# 把 bcrypt 追加到 OpenSSL::Crypto 的接口依赖（保证链接顺序在其之后）
if(WIN32 AND TARGET OpenSSL::Crypto)
    set_property(TARGET OpenSSL::Crypto APPEND PROPERTY INTERFACE_LINK_LIBRARIES bcrypt)
endif()

qt_standard_project_setup(REQUIRES 6.8)

# SWB-QML-UI 已从共享前端移除：BinEasytierUI v2 全量接管（src/qml/ui/theme|controls|shell）。
# ThirdParty/SWB-QML-UI 目录保留仅作历史参考，从不 add_subdirectory；DDE 前端只 import
# BinEasyTier 与 org.deepin.dtk，不再依赖 SwbControls（若有残留 import 需先修复再启用 DDE）。

function(add_bineasytier_library name)
    qt_add_library(${name} STATIC ${ARGN})
    # 静态库可能被链入共享模块（如 DDE 托盘插件 libbineasytierDdeTrayPlugin.so），
    # 需以位置无关代码（-fPIC）编译，否则 arm64 链接共享库时报 relocation 错误
    set_target_properties(${name} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(${name} PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/generated ${CMAKE_SOURCE_DIR}/ThirdParty/toml++)
endfunction()

add_subdirectory(src/log)

# Nayuki QR-Code-generator（MIT）：分享配置二维码的编码内核。
# 纯 C++17 无 Qt 依赖，单独成库避免污染 add_bineasytier_library 的公共 include
add_library(bineasytier_qrcodegen STATIC ThirdParty/qrcodegen/qrcodegen.cpp)
set_target_properties(bineasytier_qrcodegen PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(bineasytier_qrcodegen PUBLIC ${CMAKE_SOURCE_DIR}/ThirdParty/qrcodegen)
add_subdirectory(src/config)
add_subdirectory(src/sqlite_repository)
add_subdirectory(src/daemon_service)
add_subdirectory(src/platform)
add_subdirectory(src/system_tray)
add_subdirectory(src/core)
add_subdirectory(src/app)
if(BUILD_WITH_DDE_TRAY_PLUGIN)
    add_subdirectory(src/dde_tray_plugin)
endif()

if(WIN32)
    set(BINEASYTIER_WINDOWS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/favicon/bineasytier.ico")
    set(BINEASYTIER_WINDOWS_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets/win/app.manifest")
    set(BINEASYTIER_WINDOWS_RC "${CMAKE_CURRENT_BINARY_DIR}/BinEasyTier.rc")

    if(NOT EXISTS "${BINEASYTIER_WINDOWS_ICON}")
        message(FATAL_ERROR "Windows icon file not found: ${BINEASYTIER_WINDOWS_ICON}")
    endif()
    if(NOT EXISTS "${BINEASYTIER_WINDOWS_MANIFEST}")
        message(FATAL_ERROR "Windows manifest file not found: ${BINEASYTIER_WINDOWS_MANIFEST}")
    endif()

    # 图标 + 应用清单（RT_MANIFEST=24, id=1）。清单用于启用 comctl32 v6，
    # 平台层 TaskDialog 依赖该激活上下文。
    file(WRITE "${BINEASYTIER_WINDOWS_RC}"
        "IDI_ICON1 ICON \"${BINEASYTIER_WINDOWS_ICON}\"\n"
        "1 24 \"${BINEASYTIER_WINDOWS_MANIFEST}\"\n"
    )
    set_source_files_properties("${BINEASYTIER_WINDOWS_RC}" PROPERTIES GENERATED TRUE)
endif()

# BinEasytierUI v2 主题切换图标（月/太阳），共享前端嵌入；DDE 前端不需要
set(BINEASYTIER_APP_EXTRA_SOURCES "")
if(NOT BUILD_WITH_DDE)
    list(APPEND BINEASYTIER_APP_EXTRA_SOURCES assets/theme.qrc)
endif()

qt_add_executable(BinEasyTier
    src/main.cpp
    assets/resources.qrc
    ${BINEASYTIER_APP_EXTRA_SOURCES}
    ${BINEASYTIER_WINDOWS_RC}
)

target_include_directories(BinEasyTier PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/generated ${CMAKE_SOURCE_DIR}/ThirdParty/toml++)

set_target_properties(BinEasyTier PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

bineasytier_configure_daemon()
bineasytier_attach_daemon_to_app(BinEasyTier)

# BinEasytierUI v2 后无需链接 SwbControls 静态库（DDE 前端若重建需另行恢复）

target_link_libraries(BinEasyTier PRIVATE
    Qt6::Core
    Qt6::Sql
    Qt6::Network
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Concurrent
    Qt6::Svg
    Qt6::QuickDialogs2
    bineasytier_appsupport
)

# 非 Windows：main 用 QApplication（MessagePrompt 的 QMessageBox、托盘的
# QSystemTrayIcon 都要求它），所以可执行文件本身也要链 Widgets。
# Windows 保持 QGuiApplication + 系统原生 UI，不引入 Widgets。
if(NOT WIN32)
    target_link_libraries(BinEasyTier PRIVATE Qt6::Widgets)
endif()

if(BUILD_WITH_DDE)
    target_compile_definitions(BinEasyTier PRIVATE BINEASYTIER_WITH_DDE)
endif()

# ============================================
# QML 源:按目录组织(src/qml/*/CMakeLists.txt 各自收集,参考 SWB-QML-UI 的方式)
# 列表元素为相对 src/qml/ 的路径,兼作 QT_RESOURCE_ALIAS(qrc:/BinEasyTier/...)
#
# 前端整树条件选择(不再使用同名蒙版替换):
#   - BUILD_WITH_DDE=ON  编入 dde/ 完整 DTK 前端树(DdeMain + 自有 pages/
#     components/config_form,全部 org.deepin.dtk 控件实现)
#   - BUILD_WITH_DDE=OFF 编入 Main.qml/MainV2.qml + 共享 components/pages/ui 树
#     （控件层由 BinEasytierUI v2 提供：ui/theme|controls|primitives|form|shell）
# 两棵树存在同名类型(NetworkPage/Card/Sidebar 等),同一模块内重名类型会
# 冲突,绝不混编,只能整树二选一。
# Theme.qml(纯 QtObject 状态色)与 PageContainer.qml(纯 QtQuick 页面容器)
# 不依赖任何控件库,由两种前端共用,无条件编入;PageContainer 按类型名引用
# 页面,DDE 构建下自动解析到 dde/pages/ 同名页面。
# ============================================
set(BINEASYTIER_QML_FILES
    components/Theme.qml
    components/PageContainer.qml
)
set(BINEASYTIER_QML_FILES_ABS "")
set(BINEASYTIER_QML_SHARED_FILES "")
set(BINEASYTIER_QML_DDE_FILES "")
set(BINEASYTIER_QML_UI_FILES "")
add_subdirectory(src/qml/components)
add_subdirectory(src/qml/pages)
add_subdirectory(src/qml/dde)
# 自研 UI 层（Bin 前缀组件），与 src/qml/components、src/qml/pages 并行，逐块替换
add_subdirectory(src/qml/ui)
list(APPEND BINEASYTIER_QML_SHARED_FILES ${BINEASYTIER_QML_UI_FILES})

if(BUILD_WITH_DDE)
    list(APPEND BINEASYTIER_QML_FILES ${BINEASYTIER_QML_DDE_FILES})
else()
    list(APPEND BINEASYTIER_QML_FILES MainV2.qml ${BINEASYTIER_QML_SHARED_FILES})
endif()

foreach(qml_rel IN LISTS BINEASYTIER_QML_FILES)
    set_source_files_properties("${CMAKE_SOURCE_DIR}/src/qml/${qml_rel}"
        PROPERTIES QT_RESOURCE_ALIAS "${qml_rel}")
    list(APPEND BINEASYTIER_QML_FILES_ABS "${CMAKE_SOURCE_DIR}/src/qml/${qml_rel}")
endforeach()

# 单例类型：必须在本作用域设置（set_source_files_properties 是目录级的，
# 子目录里设置不会传到这里的 qt_add_qml_module）
foreach(qml_rel IN LISTS BINEASYTIER_QML_SINGLETON_FILES)
    set_source_files_properties("${CMAKE_SOURCE_DIR}/src/qml/${qml_rel}"
        PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
endforeach()

qt_add_qml_module(BinEasyTier
    URI BinEasyTier
    VERSION 1.0
    RESOURCE_PREFIX "/"
    QML_FILES ${BINEASYTIER_QML_FILES_ABS}
)

# ============================================
# 翻译：源语言为简体中文（qsTr/tr 直接写中文），
# 繁體/English 经 translations/*.ts 翻译并内嵌为 :/i18n/BinEasyTier_*.qm
# 注意：Qt 6.8 的 qt_add_translations 无 QM_OUTPUT_DIRECTORY（6.9 起才有，传入会被
# 静默忽略），qm 生成在 build 根目录且 qrc alias 为裸文件名，加载路径见 LanguageController
# ============================================
qt_add_translations(BinEasyTier
    TS_FILES translations/BinEasyTier_zh_TW.ts translations/BinEasyTier_en.ts
    RESOURCE_PREFIX "/i18n"
)

# lupdate 覆盖扫描：qt_add_translations 只扫描 app target 源（QML + main.cpp），
# bineasytier_appcore / bineasytier_system_tray 中的 tr() 不在其中，这里显式补扫。
# QML 侧同时覆盖共享树与 DDE 树（.ts 服务两种前端）；不用按构建模式的
# BINEASYTIER_QML_FILES（单树扫描会把另一棵树的同源条目标记为 vanished）。
# 注意不扫描 ThirdParty/（vendored 外部库的 qsTr 文案不纳入宿主翻译体系）。
file(GLOB_RECURSE BINEASYTIER_LUPDATE_QML "${CMAKE_SOURCE_DIR}/src/qml/*.qml")
add_custom_target(update-translations
    COMMAND Qt6::lupdate
            "${CMAKE_SOURCE_DIR}/src/main.cpp"
            "${CMAKE_SOURCE_DIR}/src/core/viewmodels/ConfigEditorViewModel.cpp"
            "${CMAKE_SOURCE_DIR}/src/core/viewmodels/runtime/BackendStatusViewModel.cpp"
            "${CMAKE_SOURCE_DIR}/src/core/settings"
            "${CMAKE_SOURCE_DIR}/src/app"
            "${CMAKE_SOURCE_DIR}/src/platform"
            "${CMAKE_SOURCE_DIR}/src/system_tray"
            ${BINEASYTIER_LUPDATE_QML}
            -no-obsolete
            -ts
            "${CMAKE_SOURCE_DIR}/translations/BinEasyTier_zh_TW.ts"
            "${CMAKE_SOURCE_DIR}/translations/BinEasyTier_en.ts"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "运行 lupdate 更新翻译源文件 (.ts)"
    VERBATIM
)

enable_testing()
add_subdirectory(tests)
