/*
 * 消息对话框
 * 只有一段可换行的正文 + 确定按钮，用于全局错误提示。
 */
import QtQuick
import QtQuick.Controls
import BinEasyTier

BinEasytierDialog {
    id: root

    property string text: ""

    title: qsTr("错误")
    preferredWidth: 420
    standardButtons: Dialog.Ok

    BinEasytierLabel {
        text: root.text
        wrapMode: Text.WordWrap
        width: parent ? parent.width : 360
    }
}
