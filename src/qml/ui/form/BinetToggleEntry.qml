/*
 * 开关字段
 *
 * 与其它行不同：标签占满左侧、开关贴右，没有定宽标签列，因此用 stretch 形态。
 * 外层 Item 只负责上下各留一点呼吸边距——行间距本身由所在布局控制，
 * 开关行因为高度比其他行小，不加边距会显得挤在两条输入框之间。
 */
import QtQuick
import BinEasyTier
import SwbControls

Item {
    id: root

    required property var field

    readonly property int breathing: 2

    width: parent ? parent.width : 0
    implicitHeight: row.implicitHeight + root.breathing * 2

    BinetFormRow {
        id: row

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter

        label: root.field.title
        labelMode: "stretch"

        SwbSwitch {
            checked: ConfigEditorViewModel[root.field.key]
            onToggled: ConfigEditorViewModel.setFieldValue(root.field.key, checked)
        }
    }
}
