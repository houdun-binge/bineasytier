# 自研 UI 层
#
# 与 src/qml/components 下的旧组件并行存在，按模块逐块替换：
# 新组件一律以 Bin 前缀命名，替换完成后删除对应的旧组件。
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置 QT_RESOURCE_ALIAS。

set(_ui_qml_files
    ui/BinEasytierFormat.qml
    ui/BinEasytierNodeKind.qml

    ui/theme/BinEasytierTheme.qml

    ui/controls/BinEasytierButton.qml
    ui/controls/BinEasytierLabel.qml
    ui/controls/BinEasytierTextField.qml
    ui/controls/BinEasytierTextArea.qml
    ui/controls/BinEasytierComboBox.qml
    ui/controls/BinEasytierCheckBox.qml
    ui/controls/BinEasytierSwitch.qml
    ui/controls/BinEasytierSpinBox.qml
    ui/controls/BinEasytierFrame.qml
    ui/controls/BinEasytierScrollBar.qml
    ui/controls/BinEasytierScrollView.qml
    ui/controls/BinEasytierMenu.qml
    ui/controls/BinEasytierMenuItem.qml
    ui/controls/BinEasytierMenuSeparator.qml
    ui/controls/BinEasytierToolTip.qml
    ui/controls/BinEasytierSearchField.qml
    ui/controls/BinEasytierTabBar.qml
    ui/controls/BinEasytierTabButton.qml

    ui/shell/BinEasytierWindow.qml
    ui/shell/BinEasytierGlassAmbient.qml
    ui/shell/BinEasytierTitleBarButton.qml
    ui/shell/BinEasytierNavRow.qml
    ui/shell/BinEasytierSidebar.qml

    ui/primitives/BinEasytierIconButton.qml
    ui/primitives/BinEasytierRowAction.qml
    ui/primitives/BinEasytierFilterChip.qml
    ui/primitives/BinEasytierDialog.qml
    ui/primitives/BinEasytierConfirmDialog.qml
    ui/primitives/BinEasytierChoiceDialog.qml
    ui/primitives/BinEasytierMessageDialog.qml
    ui/primitives/BinEasytierEmptyState.qml
    ui/primitives/BinEasytierDivider.qml
    ui/primitives/BinEasytierClipboard.qml
    ui/primitives/BinEasytierStatusBar.qml
    ui/primitives/BinEasytierInputDialog.qml
    ui/primitives/BinEasytierBackButton.qml

    ui/form/BinEasytierFormRow.qml
    ui/form/BinEasytierSectionTitle.qml
    ui/form/BinEasytierToggleRow.qml
    ui/form/BinEasytierFormEntry.qml
    ui/form/BinEasytierTextEntry.qml
    ui/form/BinEasytierSecretEntry.qml
    ui/form/BinEasytierChoiceEntry.qml
    ui/form/BinEasytierNumberEntry.qml
    ui/form/BinEasytierToggleEntry.qml
    ui/form/BinEasytierPathEntry.qml
    ui/form/BinEasytierKeyActions.qml
)

# 用独立变量名回传，避免覆盖父作用域里已累积的 BINEASYTIER_QML_SHARED_FILES
set(BINEASYTIER_QML_UI_FILES ${_ui_qml_files} PARENT_SCOPE)

# pragma Singleton 的文件：qt_add_qml_module 对带 QT_RESOURCE_ALIAS 的嵌套路径
# 不会自动识别，需在根目录（qt_add_qml_module 所在作用域）显式设置
# QT_QML_SINGLETON_TYPE，否则 qmldir 里只生成普通类型条目，
# 使用者拿到的是类型对象而不是实例（调用其函数会报 not a function）
set(BINEASYTIER_QML_SINGLETON_FILES
    ui/BinEasytierFormat.qml
    ui/BinEasytierNodeKind.qml
    ui/theme/BinEasytierTheme.qml
    PARENT_SCOPE)
