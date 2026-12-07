/*
 * 配置 URL 导入对话框
 *
 * 粘贴 bin:// 开头的配置 URL，确认后交给 NetworkPageViewModel 导入。
 * 取消与确认都会清空输入：上次粘进去的链接不该留在下一次的输入框里。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    title: qsTr("从 URL 导入")
    preferredWidth: 520
    standardButtons: Dialog.Ok | Dialog.Cancel

    ColumnLayout {
        width: parent ? parent.width : 480
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel { text: qsTr("粘贴 bin:// 开头的配置 URL：") }

        BinEasytierScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 80

            BinEasytierTextArea {
                id: importUrlField
                placeholderText: "bin://..."
                wrapMode: TextEdit.WrapAnywhere
            }
        }
    }

    onAccepted: NetworkPageViewModel.importConfigUrl(importUrlField.text)
    // 取消也要清：上次粘进去的链接不该留在下一次的输入框里
    onClosed: importUrlField.text = ""
}
