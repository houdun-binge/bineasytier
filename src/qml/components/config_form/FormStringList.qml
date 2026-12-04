/* @brief 字符串列表字段渲染器：包装 EditableList，按字段 key 与 ViewModel 泛化加载/写回 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/*
 * 字符串列表渲染器
 *
 * 只做三件事：把字段值交给 EditableList、把编辑器的变更写回、显示字段标题。
 * 行结构归编辑器管（loadRows / collectRows），渲染器不再碰 ListModel。
 * 写回相同内容时 ViewModel 不发信号，无自反循环。
 */
/* @brief 字符串列表渲染器根布局 */
ColumnLayout {
    id: root

    /* 字段元数据（addTitle/addDefault/dedupe 为添加对话框配置） */
    required property var field

    width: parent ? parent.width : 0

    /* ViewModel 侧当前值（NOTIFY 驱动：内容真变了才回调，写回相同内容不会自激） */
    property var values: ConfigEditorViewModel[root.field.key]
    onValuesChanged: editList.loadRows(root.values || [])

    SwbLabel {
        text: root.field.title
        font.bold: true
        visible: root.field.title !== ""
        Layout.topMargin: 4
    }

    EditableList {
        id: editList
        Layout.fillWidth: true
        addDialogTitle: root.field.addTitle ?? qsTr("添加项")
        defaultAddValue: root.field.addDefault ?? ""
        checkDuplicates: root.field.dedupe ?? false
        onChanged: ConfigEditorViewModel.setFieldValue(root.field.key, editList.collectRows())
        onDuplicateDetected: function(msg) { AppState.showError(msg) }
    }
}
