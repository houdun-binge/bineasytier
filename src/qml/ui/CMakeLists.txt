# 自研 UI 层
#
# 与 src/qml/components 下的旧组件并行存在，按模块逐块替换：
# 新组件一律以 Bin 前缀命名，替换完成后删除对应的旧组件。
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置 QT_RESOURCE_ALIAS。

set(_ui_qml_files
    ui/BinFormat.qml

    ui/theme/BinTheme.qml

    ui/controls/BinButton.qml
    ui/controls/BinLabel.qml
    ui/controls/BinTextField.qml
    ui/controls/BinTextArea.qml
    ui/controls/BinComboBox.qml
    ui/controls/BinCheckBox.qml
    ui/controls/BinSwitch.qml
    ui/controls/BinSpinBox.qml
    ui/controls/BinFrame.qml
    ui/controls/BinScrollBar.qml
    ui/controls/BinScrollView.qml
    ui/controls/BinMenu.qml
    ui/controls/BinMenuItem.qml
    ui/controls/BinMenuSeparator.qml
    ui/controls/BinToolTip.qml
    ui/controls/BinSearchField.qml
    ui/controls/BinTabBar.qml
    ui/controls/BinTabButton.qml

    ui/shell/BinWindow.qml
    ui/shell/BinGlassAmbient.qml
    ui/shell/BinTitleBarButton.qml
    ui/shell/BinNavRow.qml
    ui/shell/BinSidebar.qml

    ui/primitives/BinIconButton.qml
    ui/primitives/BinRowAction.qml
    ui/primitives/BinFilterChip.qml
    ui/primitives/BinDialog.qml
    ui/primitives/BinConfirmDialog.qml
    ui/primitives/BinChoiceDialog.qml
    ui/primitives/BinMessageDialog.qml
    ui/primitives/BinEmptyState.qml
    ui/primitives/BinDivider.qml
    ui/primitives/BinClipboard.qml
    ui/primitives/BinStatusBar.qml
    ui/primitives/BinInputDialog.qml
    ui/primitives/BinBackButton.qml

    ui/form/BinFormRow.qml
    ui/form/BinSectionTitle.qml
    ui/form/BinToggleRow.qml
    ui/form/BinFormEntry.qml
    ui/form/BinTextEntry.qml
    ui/form/BinSecretEntry.qml
    ui/form/BinChoiceEntry.qml
    ui/form/BinNumberEntry.qml
    ui/form/BinToggleEntry.qml
    ui/form/BinPathEntry.qml
    ui/form/BinKeyActions.qml
)

# 用独立变量名回传，避免覆盖父作用域里已累积的 BINET_QML_SHARED_FILES
set(BINET_QML_UI_FILES ${_ui_qml_files} PARENT_SCOPE)

# pragma Singleton 的文件：qt_add_qml_module 对带 QT_RESOURCE_ALIAS 的嵌套路径
# 不会自动识别，需在根目录（qt_add_qml_module 所在作用域）显式设置
# QT_QML_SINGLETON_TYPE，否则 qmldir 里只生成普通类型条目，
# 使用者拿到的是类型对象而不是实例（调用其函数会报 not a function）
set(BINET_QML_SINGLETON_FILES ui/BinFormat.qml ui/theme/BinTheme.qml PARENT_SCOPE)
