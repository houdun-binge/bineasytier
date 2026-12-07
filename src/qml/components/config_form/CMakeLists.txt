# 共享前端(SwbControls 风格)的配置表单渲染器(数据驱动配置表单)
# 与被渲染器专用的列表编辑器组件:仅非 DDE 构建编入。
# DDE 构建使用 dde/config_form/ 下的 DTK 版渲染器。
# 列表元素为相对 src/qml/ 的路径,由根 CMake 统一设置 QT_RESOURCE_ALIAS。

set(_config_form_qml
    components/config_form/FormStringList.qml
    components/config_form/FormServerList.qml
    components/config_form/FormProxyNetworkList.qml
    components/config_form/EditableList.qml
    components/config_form/EditableListItem.qml
    components/config_form/ServerListItem.qml
    components/config_form/ProxyNetworkListItem.qml
    components/config_form/ProxyNetworkEditDialog.qml
    components/config_form/ImportNodesDialog.qml
    components/config_form/ImportNodeRow.qml
    components/config_form/ConfigUrlImportDialog.qml
    components/config_form/ConfigUrlExportDialog.qml
)
list(APPEND BINEASYTIER_QML_SHARED_FILES ${_config_form_qml})

set(BINEASYTIER_QML_SHARED_FILES ${BINEASYTIER_QML_SHARED_FILES} PARENT_SCOPE)
