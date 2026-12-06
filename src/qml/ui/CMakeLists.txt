# 自研 UI 层
#
# 与 src/qml/components 下的旧组件并行存在，按模块逐块替换：
# 新组件一律以 Binet 前缀命名，替换完成后删除对应的旧组件。
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置 QT_RESOURCE_ALIAS。

set(_ui_qml_files
    ui/BinetFormat.qml

    ui/theme/BinetTheme.qml

    ui/controls/BinetButton.qml
    ui/controls/BinetLabel.qml
    ui/controls/BinetTextField.qml
    ui/controls/BinetTextArea.qml
    ui/controls/BinetComboBox.qml
    ui/controls/BinetCheckBox.qml
    ui/controls/BinetSwitch.qml
    ui/controls/BinetSpinBox.qml
    ui/controls/BinetFrame.qml
    ui/controls/BinetScrollBar.qml
    ui/controls/BinetScrollView.qml
    ui/controls/BinetMenu.qml
    ui/controls/BinetMenuItem.qml
    ui/controls/BinetMenuSeparator.qml
    ui/controls/BinetToolTip.qml
    ui/controls/BinetSearchField.qml
    ui/controls/BinetTabBar.qml
    ui/controls/BinetTabButton.qml

    ui/shell/BinetWindow.qml
    ui/shell/BinetGlassAmbient.qml
    ui/shell/BinetTitleBarButton.qml
    ui/shell/BinetNavRow.qml
    ui/shell/BinetSidebar.qml

    ui/primitives/BinetIconButton.qml
    ui/primitives/BinetRowAction.qml
    ui/primitives/BinetFilterChip.qml
    ui/primitives/BinetDialog.qml
    ui/primitives/BinetConfirmDialog.qml
    ui/primitives/BinetChoiceDialog.qml
    ui/primitives/BinetMessageDialog.qml
    ui/primitives/BinetEmptyState.qml
    ui/primitives/BinetDivider.qml
    ui/primitives/BinetClipboard.qml
    ui/primitives/BinetStatusBar.qml
    ui/primitives/BinetInputDialog.qml
    ui/primitives/BinetBackButton.qml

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

# pragma Singleton 的文件：qt_add_qml_module 对带 QT_RESOURCE_ALIAS 的嵌套路径
# 不会自动识别，需在根目录（qt_add_qml_module 所在作用域）显式设置
# QT_QML_SINGLETON_TYPE，否则 qmldir 里只生成普通类型条目，
# 使用者拿到的是类型对象而不是实例（调用其函数会报 not a function）
set(BINET_QML_SINGLETON_FILES ui/BinetFormat.qml ui/theme/BinetTheme.qml PARENT_SCOPE)
