/*
 * 通用字符串列表编辑器
 *
 * 管理一组同构的字符串项（端口、监听地址、CIDR 等），支持添加、编辑、删除。
 * 行渲染走通用的 EditableListItem，本组件只负责数据与对话框。
 *
 * 定制点：
 *   itemKey           列表项里存值用的角色名，默认 "value"
 *   addDialogTitle    添加按钮与对话框标题；编辑标题由它按「添加」前缀推导
 *   defaultAddValue   添加时的预填值
 *   checkDuplicates   添加/编辑时是否做重复检查（重复时发 duplicateDetected）
 *
 * 列表变更后发 changed()，由外层渲染器写回 ViewModel。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    /* 内部列表模型，外部经 alias 直接读写 */
    property alias model: listModel

    /* 列表项里存值的角色名 */
    property string itemKey: "value"

    /* 添加时是否检查重复项 */
    property bool checkDuplicates: false
    /* 添加按钮与对话框标题 */
    property string addDialogTitle: qsTr("添加项")
    /* 添加时的预填值 */
    property string defaultAddValue: ""

    /* 列表增删改后发出 */
    signal changed()
    /* 校验未通过时发出，参数为提示文案 */
    signal duplicateDetected(string msg)

    /* 单行行高，与列表高度计算共用 */
    readonly property int rowHeight: 38

    spacing: BinEasytierTheme.spaceXs

    Theme { id: appTheme }

    /* 编辑标题：把「添加」前缀换成「编辑」，没有该前缀时用通用文案 */
    function editDialogTitle() {
        const prefix = qsTr("添加")
        return root.addDialogTitle.indexOf(prefix) === 0
            ? qsTr("编辑") + root.addDialogTitle.substring(prefix.length)
            : qsTr("编辑项")
    }

    ListModel { id: listModel }

    /* 整体载入：清空后按 values 重建（字符串数组）。不发 changed() */
    function loadRows(values) {
        listModel.clear()
        for (let i = 0; i < values.length; ++i) {
            const item = {}
            item[root.itemKey] = values[i]
            listModel.append(item)
        }
    }

    /* 取出全部值，供外层写回 ViewModel */
    function collectRows() {
        const values = []
        for (let i = 0; i < listModel.count; ++i)
            values.push(listModel.get(i)[root.itemKey])
        return values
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
            itemText: model[root.itemKey]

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
        text: root.addDialogTitle
        textColor: appTheme.statusGreen
        onClicked: addDialog.openForAdd()
    }

    /* 添加/编辑对话框：editingIndex 区分模式（-1 添加，>=0 编辑） */
    BinEasytierDialog {
        id: addDialog

        title: editingIndex >= 0 ? root.editDialogTitle() : root.addDialogTitle
        preferredWidth: 420
        standardButtons: Dialog.Ok | Dialog.Cancel

        property int editingIndex: -1

        function openForAdd() {
            editingIndex = -1
            editField.text = root.defaultAddValue
            open()
        }

        function openForEdit(idx) {
            editingIndex = idx
            editField.text = listModel.get(idx)[root.itemKey]
            open()
        }

        /* 提交：非空校验 → 去重（编辑时排除自身）→ 原位更新或追加 */
        function submit() {
            const value = editField.text.trim()
            if (!value)
                return

            if (root.checkDuplicates) {
                for (let i = 0; i < listModel.count; ++i) {
                    if (i !== editingIndex && listModel.get(i)[root.itemKey] === value) {
                        root.duplicateDetected(qsTr("已存在相同的项"))
                        return
                    }
                }
            }

            if (editingIndex >= 0) {
                listModel.setProperty(editingIndex, root.itemKey, value)
            } else {
                const item = {}
                item[root.itemKey] = value
                listModel.append(item)
            }

            editingIndex = -1
            root.changed()
        }

        BinEasytierTextField {
            id: editField

            width: parent ? parent.width : 360
            placeholderText: root.defaultAddValue
            onAccepted: addDialog.submit()
        }

        onOpened: {
            editField.forceActiveFocus()
            editField.selectAll()
        }

        onAccepted: submit()
    }
}
