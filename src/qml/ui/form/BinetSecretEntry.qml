/*
 * 密码字段
 * 输入框右侧挂一个明文切换按钮：明文与否只是本组件的 UI 状态，不进入 ViewModel。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

BinetFormRow {
    id: root

    required property var field

    /* 当前是否明文显示 */
    property bool revealed: false

    label: root.field.title

    Item {
        Layout.fillWidth: true
        implicitHeight: secretField.implicitHeight

        SwbTextField {
            id: secretField

            anchors.fill: parent
            // 给右侧切换按钮留出空间，避免长密钥被按钮压住
            rightPadding: revealButton.width + SwbTheme.spaceSm
            placeholderText: root.field.placeholder ?? ""
            text: ConfigEditorViewModel[root.field.key]
            echoMode: root.revealed ? TextInput.Normal : TextInput.Password
            onTextEdited: ConfigEditorViewModel.setFieldValue(root.field.key, text)
        }

        BinetIconButton {
            id: revealButton

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            source: root.revealed ? "qrc:/icons/eye-slash.svg" : "qrc:/icons/eye.svg"
            tint: SwbTheme.mutedForeground
            dimension: 30
            onClicked: root.revealed = !root.revealed
        }
    }
}
