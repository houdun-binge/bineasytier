# 自研 UI 层
#
# 与 src/qml/components 下的旧组件并行存在，按模块逐块替换：
# 新组件一律以 Binet 前缀命名，替换完成后删除对应的旧组件。
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置 QT_RESOURCE_ALIAS。

set(_ui_qml_files
    ui/primitives/BinetIconButton.qml
    ui/primitives/BinetRowAction.qml
    ui/primitives/BinetDialog.qml
    ui/primitives/BinetMessageDialog.qml
    ui/primitives/BinetEmptyState.qml
    ui/primitives/BinetDivider.qml
    ui/primitives/BinetClipboard.qml
    ui/primitives/BinetStatusBar.qml

    ui/form/BinetFormRow.qml
    ui/form/BinetSectionTitle.qml
    ui/form/BinetToggleRow.qml
    ui/form/BinetFormEntry.qml
    ui/form/BinetTextEntry.qml
    ui/form/BinetSecretEntry.qml
    ui/form/BinetChoiceEntry.qml
    ui/form/BinetNumberEntry.qml
    ui/form/BinetToggleEntry.qml
    ui/form/BinetPathEntry.qml
    ui/form/BinetKeyActions.qml
)

# 用独立变量名回传，避免覆盖父作用域里已累积的 BINET_QML_SHARED_FILES
set(BINET_QML_UI_FILES ${_ui_qml_files} PARENT_SCOPE)
