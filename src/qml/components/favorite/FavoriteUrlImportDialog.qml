/*
 * 从 URL 导入收藏节点对话框
 *
 * 输入一个 JSON 地址，确认后交给 FavoriteNodeViewModel 拉取导入。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    title: qsTr("从 URL 导入节点")
    preferredWidth: 420
    standardButtons: Dialog.Ok | Dialog.Cancel

    ColumnLayout {
        width: parent ? parent.width : 360
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel { text: qsTr("节点 JSON 地址（http/https）") }

        BinEasytierTextField {
            id: importUrlField

            Layout.fillWidth: true
            placeholderText: qsTr("https://example.com/nodes.json")
            inputMethodHints: Qt.ImhUrlCharactersOnly
        }
    }

    function openAndFocus() {
        importUrlField.text = ""
        dialog.open()
    }

    onOpened: importUrlField.forceActiveFocus()

    onAccepted: {
        const url = importUrlField.text.trim()
        if (url)
            FavoriteNodeViewModel.importNodesFromUrl(url)
    }
}
