/*
 * 下拉选择字段
 *
 * 字段元数据里的 options 是 [{ text, value }]，控件索引按 value 反查，
 * 因此 ViewModel 里存的是语义值而不是下标——重排选项不会让已存配置串值。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

BinetFormRow {
    id: root

    required property var field

    label: root.field.title

    SwbComboBox {
        id: combo

        Layout.fillWidth: true
        textRole: "text"
        model: root.field.options

        /* 当前值 → 索引；未命中时退回首项，避免出现空选择 */
        currentIndex: {
            const current = ConfigEditorViewModel[root.field.key]
            const list = combo.model
            for (let i = 0; i < list.length; ++i) {
                if (list[i].value === current)
                    return i
            }
            return 0
        }

        onActivated: function(index) {
            ConfigEditorViewModel.setFieldValue(root.field.key, combo.model[index].value)
        }
    }
}
