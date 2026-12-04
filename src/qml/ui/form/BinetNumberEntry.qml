/*
 * 数值字段
 * 取值范围来自字段元数据的 from / to，用户调整后立即写回。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

BinetFormRow {
    id: root

    required property var field

    label: root.field.title

    SwbSpinBox {
        Layout.fillWidth: true
        from: root.field.from ?? 0
        to: root.field.to ?? 99
        value: ConfigEditorViewModel[root.field.key]
        onValueModified: ConfigEditorViewModel.setFieldValue(root.field.key, value)
    }
}
