/*
 * 文本输入对话框
 *
 * 一个输入框 + 确定/取消的通用骨架：标题、占位文案、预填文本由调用方给定，
 * 确认时通过 submitted(text) 回传（已 trim）。空文本不会触发 submitted。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    preferredWidth: 420
    standardButtons: Dialog.Ok | Dialog.Cancel

    /* 输入框占位文案 */
    property string placeholderText: ""
    /* 输入框上方说明文案；为空时不显示 */
    property string labelText: ""

    /* 确认时发出，携带 trim 后的输入；空输入不发出 */
    signal submitted(string text)

    function openWith(initialText) {
        inputField.text = initialText || ""
        dialog.open()
    }

    ColumnLayout {
        width: parent ? parent.width : 360
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel {
            visible: dialog.labelText !== ""
            text: dialog.labelText
            color: BinEasytierTheme.mutedForeground
        }

        BinEasytierTextField {
            id: inputField

            Layout.fillWidth: true
            placeholderText: dialog.placeholderText
        }
    }

    onOpened: {
        inputField.forceActiveFocus()
        inputField.selectAll()
    }

    onAccepted: {
        const value = inputField.text.trim()
        if (value !== "")
            dialog.submitted(value)
    }
}
