/*
 * 服务器地址列表编辑器
 *
 * 管理 uri + publicKey 两项，支持添加、编辑、删除，写入前做非空与 uri 去重检查。
 * 行渲染走通用的 EditableListItem，本组件只负责数据与对话框。
 * 列表变更后发出 changed()，由外层渲染器写回 ViewModel。
 *
 * ListModel 是本组件的内部模型（不是外部模型），编辑/删除都直接作用在它上面；
 * 重复 uri 不直接弹错误，而是发 duplicateDetected(msg)，交由页面统一提示。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    /* 内部列表模型，每项含 uri 与 publicKey */
    property alias model: listModel

    /* 列表增删改后发出，外层据此写回 ViewModel */
    signal changed()
    /* 检测到重复 uri 时发出，参数为提示文案 */
    signal duplicateDetected(string msg)

    /* 单行行高，与列表高度计算共用 */
    readonly property int rowHeight: 38

    spacing: BinEasytierTheme.spaceXs

    Theme { id: appTheme }

    ListModel { id: listModel }

    /* 整体载入：清空后按 rows 重建（元素需含 uri，publicKey 可省）。不发 changed() */
    function loadRows(rows) {
        listModel.clear()
        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i]
            listModel.append({ uri: row.uri, publicKey: row.publicKey || "" })
        }
    }

    /* 批量追加：跳过 uri 已存在的项，有实际新增时发一次 changed()，返回新增条数 */
    function appendRows(rows) {
        let added = 0
        for (let i = 0; i < rows.length; ++i) {
            const uri = rows[i] ? rows[i].uri : ""
            if (!uri || indexOfUri(uri) >= 0)
                continue
            listModel.append({ uri: uri, publicKey: rows[i].publicKey || "" })
            ++added
        }
        if (added > 0)
            root.changed()
        return added
    }

    /* 取出全部行（普通对象副本），供外层写回 ViewModel */
    function collectRows() {
        const rows = []
        for (let i = 0; i < listModel.count; ++i) {
            const item = listModel.get(i)
            rows.push({ uri: item.uri, publicKey: item.publicKey })
        }
        return rows
    }

    /* 指定 uri 的行号，不存在返回 -1 */
    function indexOfUri(uri) {
        for (let i = 0; i < listModel.count; ++i) {
            if (listModel.get(i).uri === uri)
                return i
        }
        return -1
    }

    ListView {
        id: listView

        Layout.fillWidth: true
        Layout.preferredHeight: listModel.count === 0 ? 0 : listModel.count * root.rowHeight
        spacing: 0
        model: listModel
        interactive: false

        delegate: EditableListItem {
            required property int index
            required property var model

            itemIndex: index
            itemText: model.uri + (model.publicKey ? qsTr("【安全】") : "")
            emphasized: model.publicKey !== ""

            onEditRequested: addDialog.openForEdit(index)
            onRemoveRequested: function(idx) {
                listModel.remove(idx)
                root.changed()
            }
        }
    }

    BinEasytierButton {
        Layout.fillWidth: true
        variant: "ghost"
        size: "sm"
        text: qsTr("添加服务器地址")
        textColor: appTheme.statusGreen
        onClicked: addDialog.openForAdd()
    }

    /* 添加/编辑对话框：editingIndex 区分模式（-1 添加，>=0 编辑） */
    BinEasytierDialog {
        id: addDialog

        title: editingIndex >= 0 ? qsTr("编辑服务器地址") : qsTr("添加服务器地址")
        preferredWidth: 420
        standardButtons: Dialog.Ok | Dialog.Cancel

        property int editingIndex: -1

        function openForAdd() {
            editingIndex = -1
            uriField.text = ""
            publicKeyField.text = ""
            open()
        }

        function openForEdit(idx) {
            editingIndex = idx
            const item = listModel.get(idx)
            uriField.text = item.uri
            publicKeyField.text = item.publicKey || ""
            open()
        }

        /* 提交：非空校验 → 去重（编辑时排除自身）→ 原位更新或追加 */
        function submit() {
            const uri = uriField.text.trim()
            if (!uri)
                return

            const duplicate = root.indexOfUri(uri)
            if (duplicate >= 0 && duplicate !== editingIndex) {
                root.duplicateDetected(qsTr("服务器地址已存在"))
                return
            }

            const entry = { uri: uri, publicKey: publicKeyField.text.trim() }
            if (editingIndex >= 0)
                listModel.set(editingIndex, entry)
            else
                listModel.append(entry)

            editingIndex = -1
            root.changed()
        }

        ColumnLayout {
            width: parent ? parent.width : 360
            spacing: BinEasytierTheme.spaceSm

            BinEasytierLabel { text: qsTr("服务器地址（必填）") }

            BinEasytierTextField {
                id: uriField

                Layout.fillWidth: true
                placeholderText: "tcp://example.com:11010"
                onAccepted: addDialog.submit()
            }

            BinEasytierLabel { text: qsTr("服务器公钥（选填）") }

            BinEasytierTextField {
                id: publicKeyField

                Layout.fillWidth: true
                placeholderText: qsTr("留空表示不使用公钥验证")
                onAccepted: addDialog.submit()
            }
        }

        onOpened: {
            uriField.forceActiveFocus()
            uriField.selectAll()
        }

        onAccepted: submit()
    }
}
