/*
 * 文本字段
 * 值与 ViewModel 双向对齐：值变则控件刷新，用户编辑则写回。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

BinetFormRow {
    id: root

    required property var field

    label: root.field.title

    SwbTextField {
        Layout.fillWidth: true
        placeholderText: root.field.placeholder ?? ""
        text: ConfigEditorViewModel[root.field.key]
        onTextEdited: ConfigEditorViewModel.setFieldValue(root.field.key, text)
    }
}
