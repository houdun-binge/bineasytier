/*
 * 收藏节点编辑对话框
 *
 * 新增（nodeId < 0）与编辑共用一套表单：字段由 openFor() 预填，
 * 提交目标由编辑模式决定（updateNode / addNode）。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    title: dialog.editMode ? qsTr("编辑节点") : qsTr("添加节点")
    preferredWidth: 420
    standardButtons: Dialog.Ok | Dialog.Cancel

    /* 正在编辑的节点 ID；-1 表示新增 */
    property int editNodeId: -1
    /* 是否编辑既有节点：由 editNodeId 派生 */
    readonly property bool editMode: dialog.editNodeId >= 0

    /* 按编辑目标预填字段并打开 */
    function openFor(nodeId, name, uri, publicKey) {
        dialog.editNodeId = nodeId
        nameField.text = name || ""
        uriField.text = uri || ""
        publicKeyField.text = publicKey || ""
        dialog.open()
    }

    ColumnLayout {
        width: parent ? parent.width : 360
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel { text: qsTr("节点名称（必填）") }

        BinEasytierTextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: qsTr("请输入节点名称")
        }

        BinEasytierLabel { text: qsTr("节点地址（必填）") }

        BinEasytierTextField {
            id: uriField
            Layout.fillWidth: true
            placeholderText: qsTr("例如：tcp://example.com:27773")
        }

        BinEasytierLabel { text: qsTr("节点公钥（选填）") }

        BinEasytierTextField {
            id: publicKeyField
            Layout.fillWidth: true
            placeholderText: qsTr("留空表示不使用公钥验证")
        }
    }

    onOpened: nameField.forceActiveFocus()

    onAccepted: {
        const name = nameField.text.trim()
        const uri = uriField.text.trim()
        const publicKey = publicKeyField.text.trim()

        if (!name || !uri)
            return

        if (dialog.editMode)
            FavoriteNodeViewModel.updateNode(dialog.editNodeId, name, uri, publicKey)
        else
            FavoriteNodeViewModel.addNode(name, uri, publicKey)
    }
}
