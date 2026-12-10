find_package(Qt6 REQUIRED COMPONENTS Core Sql Network Test Widgets Quick)

# 创建单个 CTest 测试可执行文件。用法：
#   add_core_test(tst_xxx tst_xxx.cpp)
#   target_link_libraries(tst_xxx PRIVATE bineasytier_xxx)   # 链接被测模块
function(add_core_test name)
    qt_add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_BINARY_DIR}/generated
        ${CMAKE_SOURCE_DIR}/ThirdParty/toml++
    )
    target_link_libraries(${name} PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Network
        Qt6::Test
        Qt6::Widgets
        Qt6::Quick
    )
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_core_test(tst_network_conf tst_network_conf.cpp)
target_link_libraries(tst_network_conf PRIVATE bineasytier_config)

add_core_test(tst_x25519_key_helper tst_x25519_key_helper.cpp)
target_link_libraries(tst_x25519_key_helper PRIVATE bineasytier_config)

add_core_test(tst_config_url_codec tst_config_url_codec.cpp)
target_link_libraries(tst_config_url_codec PRIVATE bineasytier_config)

add_core_test(tst_sqlite_repository tst_sqlite_repository.cpp)
target_link_libraries(tst_sqlite_repository PRIVATE bineasytier_sqlite_repository)

add_core_test(tst_config_list_model tst_config_list_model.cpp)
target_link_libraries(tst_config_list_model PRIVATE bineasytier_appcore)

add_core_test(tst_config_editor_viewmodel tst_config_editor_viewmodel.cpp)
target_link_libraries(tst_config_editor_viewmodel PRIVATE bineasytier_appcore)

add_core_test(tst_config_auto_save_gate tst_config_auto_save_gate.cpp)
target_link_libraries(tst_config_auto_save_gate PRIVATE bineasytier_appcore)

# 节点拨测：本机起监听端口，覆盖成功/拒绝/协议不支持/去重/取消五条路径
add_core_test(tst_node_latency_tester tst_node_latency_tester.cpp)
target_link_libraries(tst_node_latency_tester PRIVATE bineasytier_appcore)

# 在线节点分段契约：类别判定、类别优先排序、段首标记与段内计数、隐藏服务器可恢复
add_core_test(tst_node_info_model tst_node_info_model.cpp)
target_link_libraries(tst_node_info_model PRIVATE bineasytier_appcore)

# QML 冒烟测试的公共装配：经构建树模块目录加载真实 QML，并把同一份 QML 与图标
# 资源嵌入测试进程（模块 qmldir 带 prefer :/BinEasyTier/，类型从 qrc 解析）。
# 仅非 DDE 构建注册：DDE 构建无共享前端可加载（整树条件选择），
# 且 DTK 渲染器不宜在无 DTK 环境实例化。
function(bineasytier_add_qml_smoke_test name)
    if(BUILD_WITH_DDE)
        return()
    endif()

    add_core_test(${name} ${name}.cpp
        ${CMAKE_SOURCE_DIR}/assets/resources.qrc
        # BinEasytierUI v2 明暗切换图标（qrc:/swb/theme/*.svg）：主程序里由根 CMake 加入，
        # 测试进程若不带，Sidebar 一渲染就报 "Cannot open"
        ${CMAKE_SOURCE_DIR}/assets/theme.qrc)
    target_link_libraries(${name} PRIVATE bineasytier_appsupport)
    target_compile_definitions(${name} PRIVATE
        BINEASYTIER_TEST_QML_DIR="${CMAKE_BINARY_DIR}"
        BINEASYTIER_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    # BINEASYTIER_QML_FILES 元素为相对 src/qml 的路径，兼作 QT_RESOURCE_ALIAS
    set(qml_abs "")
    foreach(qml_rel IN LISTS BINEASYTIER_QML_FILES)
        list(APPEND qml_abs "${CMAKE_SOURCE_DIR}/src/qml/${qml_rel}")
        set_source_files_properties("${CMAKE_SOURCE_DIR}/src/qml/${qml_rel}" PROPERTIES QT_RESOURCE_ALIAS "${qml_rel}")
    endforeach()
    qt_add_resources(${name} "${name}_qml" PREFIX "/BinEasyTier" FILES ${qml_abs})
endfunction()

# 网络配置编辑器薄壳：验证数据驱动表单按 formSections 元数据完成实例化
bineasytier_add_qml_smoke_test(tst_network_options_smoke)

# 临时节点密钥对话框：验证五种视图状态各渲染一次且无 QML 错误
bineasytier_add_qml_smoke_test(tst_credential_dialog_smoke)

# 表单三个列表编辑器：塞入数据后验证行 delegate 的角色绑定
bineasytier_add_qml_smoke_test(tst_list_editor_smoke)

# 节点收藏页：带数据渲染行，并验证测速结果写入能刷新界面
bineasytier_add_qml_smoke_test(tst_favorite_nodes_smoke)

# 页面容器：四个页面依次加载并完成进场动画
bineasytier_add_qml_smoke_test(tst_page_container_smoke)

# 实例列表：有配置时行 delegate 实例化，两个对话框可打开
bineasytier_add_qml_smoke_test(tst_instance_list_smoke)

# 主窗口：三块骨架实例化 + 侧边栏点击同步页面索引
bineasytier_add_qml_smoke_test(tst_main_window_smoke)

# 运行状态页：注入节点数据后 delegate 与流量面板实例化
bineasytier_add_qml_smoke_test(tst_runtime_status_smoke)

# BinEasytierSwitch 布局回归：开关控件不得越过详情卡片右边框（历史压线 bug）
bineasytier_add_qml_smoke_test(tst_switch_layout_probe)

# 对话框 footer 主题化回归：标准按钮走 BinEasytierButton 且文案已本地化
bineasytier_add_qml_smoke_test(tst_dialog_snapshot)

# 视觉抓帧工具：BINEASYTIER_SNAPSHOT_DIR 未设置时 QSKIP，常规回归不受影响
bineasytier_add_qml_smoke_test(tst_new_network_wizard_smoke)
bineasytier_add_qml_smoke_test(tst_snapshot_pages)

add_core_test(tst_favorite_node_repository tst_favorite_node_repository.cpp)
target_link_libraries(tst_favorite_node_repository PRIVATE bineasytier_sqlite_repository)

add_core_test(tst_daemon_client tst_daemon_client.cpp)
# 同时覆盖 DaemonClient（bineasytier_daemon_service）与 BackendStatusViewModel（bineasytier_appcore）的历史混合测试
target_link_libraries(tst_daemon_client PRIVATE bineasytier_appcore)

add_core_test(tst_credential_service tst_credential_service.cpp)
target_link_libraries(tst_credential_service PRIVATE bineasytier_appcore)

add_core_test(tst_credential_list_model tst_credential_list_model.cpp)
target_link_libraries(tst_credential_list_model PRIVATE bineasytier_appcore)

add_core_test(tst_autostart_helper tst_autostart_helper.cpp)
target_link_libraries(tst_autostart_helper PRIVATE bineasytier_platform)

add_core_test(tst_daemon_register_helper tst_daemon_register_helper.cpp)
target_link_libraries(tst_daemon_register_helper PRIVATE bineasytier_platform)

add_core_test(tst_settings_store tst_settings_store.cpp)
target_link_libraries(tst_settings_store PRIVATE bineasytier_appcore)

# 旧品牌数据迁移：只补缺、不覆盖、标记幂等
add_core_test(tst_legacy_brand_migration tst_legacy_brand_migration.cpp)
target_link_libraries(tst_legacy_brand_migration PRIVATE bineasytier_appcore)

add_core_test(tst_settings_viewmodel tst_settings_viewmodel.cpp)
target_link_libraries(tst_settings_viewmodel PRIVATE bineasytier_appcore bineasytier_platform)

add_core_test(tst_favorite_node_json_codec tst_favorite_node_json_codec.cpp)
target_link_libraries(tst_favorite_node_json_codec PRIVATE bineasytier_appcore)

add_core_test(tst_favorite_node_import_export_service tst_favorite_node_import_export_service.cpp)
target_link_libraries(tst_favorite_node_import_export_service PRIVATE bineasytier_appcore)

add_core_test(tst_favorite_node_viewmodel tst_favorite_node_viewmodel.cpp)
target_link_libraries(tst_favorite_node_viewmodel PRIVATE bineasytier_appcore)

add_core_test(tst_import_nodes_viewmodel tst_import_nodes_viewmodel.cpp)
target_link_libraries(tst_import_nodes_viewmodel PRIVATE bineasytier_appcore)

add_core_test(tst_app_services tst_app_services.cpp)
target_link_libraries(tst_app_services PRIVATE bineasytier_appsupport)

# 剪贴板分享链接检测：判定/守卫/防重入/持久化（剪贴板文本经缝隙注入）
add_core_test(tst_clipboard_config_watcher tst_clipboard_config_watcher.cpp)
target_link_libraries(tst_clipboard_config_watcher PRIVATE bineasytier_appsupport bineasytier_config)

add_core_test(tst_vpn_runtime_service tst_vpn_runtime_service.cpp)
target_link_libraries(tst_vpn_runtime_service PRIVATE bineasytier_appcore)

add_core_test(tst_runtime_decoder tst_runtime_decoder.cpp)
target_link_libraries(tst_runtime_decoder PRIVATE bineasytier_appcore)

add_core_test(tst_dangerous_operation_service tst_dangerous_operation_service.cpp)
target_link_libraries(tst_dangerous_operation_service PRIVATE bineasytier_appcore)

add_core_test(tst_log_repository tst_log_repository.cpp)
target_link_libraries(tst_log_repository PRIVATE bineasytier_sqlite_repository)

add_core_test(tst_log_bus tst_log_bus.cpp)
target_link_libraries(tst_log_bus PRIVATE bineasytier_appcore bineasytier_sqlite_repository bineasytier_log)

add_core_test(tst_tray_message_bus tst_tray_message_bus.cpp)
target_link_libraries(tst_tray_message_bus PRIVATE bineasytier_system_tray)

add_core_test(tst_system_tray_manager tst_system_tray_manager.cpp)
target_link_libraries(tst_system_tray_manager PRIVATE bineasytier_system_tray)

add_core_test(tst_app_launch_manager tst_app_launch_manager.cpp)
target_link_libraries(tst_app_launch_manager PRIVATE bineasytier_appsupport)

# 分享二维码图像源：结构契约（方阵/静区/finder）、长 URL、超长降级、编码往返
add_core_test(tst_qr_code_provider tst_qr_code_provider.cpp)
target_link_libraries(tst_qr_code_provider PRIVATE bineasytier_appsupport)

# 导出 URL 对话框：image://qr/ 装配层集成（常规 Ready + 抓帧、超长降级）
bineasytier_add_qml_smoke_test(tst_config_url_export_dialog)

# DDE 托盘插件专属测试（tests/dde/）
if(BUILD_WITH_DDE_TRAY_PLUGIN)
    add_subdirectory(dde)
endif()
