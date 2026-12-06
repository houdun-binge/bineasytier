/*
 * 配置 URL 导出展示对话框
 *
 * 只读文本域展示生成的分享 URL，附复制按钮。
 * URL 由调用方生成后经 openWith() 传入，本组件不关心生成过程。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinDialog {
    id: dialog

    title: qsTr("导出 URL")
    preferredWidth: 520

    BinClipboard { id: clipboard }

    /* 填入 URL 并打开 */
    function openWith(url) {
        exportUrlField.text = url
        dialog.open()
    }

    ColumnLayout {
        width: parent ? parent.width : 480
        spacing: BinTheme.spaceSm

        BinLabel { text: qsTr("复制以下 URL 即可分享配置：") }

        BinScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 100

            BinTextArea {
                id: exportUrlField
                readOnly: true
                wrapMode: TextEdit.WrapAnywhere
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: BinTheme.spaceSm

            Item { Layout.fillWidth: true }

            BinButton {
                text: qsTr("复制")
                onClicked: clipboard.copy(exportUrlField.text)
            }

            BinButton {
                variant: "outline"
                text: qsTr("确定")
                onClicked: dialog.close()
            }
        }
    }
}
