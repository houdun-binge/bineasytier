/*
 * 代理子网列表编辑器
 *
 * 每项是 cidr + mappedCidr + allow（允许协议）。allow 在 ListModel 里以逗号字符串
 * 存储——Qt6 ListModel 的数组角色经 get/setProperty 读写并不可靠——对外仍兼容数组入参。
 * 行渲染走通用的 EditableListItem（双行：网段 + 协议），编辑表单在
 * ProxyNetworkEditDialog，本组件只负责数据装载/收集与行编排。
 *
 * 对话框的校验结果通过 invalidEntry 转发为 duplicateDetected(msg)，
 * 交由页面统一提示；写入成功转发为 changed()。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

ColumnLayout {
    id: root

    /* 内部列表模型，每项含 cidr / mappedCidr / allow */
    property alias model: listModel

    /* 列表增删改后发出，外层据此写回 ViewModel */
    signal changed()
    /* 校验未通过时发出，参数为提示文案 */
    signal duplicateDetected(string msg)

    /* 双行行高，与列表高度计算共用 */
    readonly property int rowHeight: 42

    spacing: SwbTheme.spaceXs

    Theme { id: appTheme }

    /* allow 归一化与文案在编辑对话框里统一维护，这里只转发 */
    function normalizedAllow(allow) {
        return addDialog.normalizedAllow(allow)
    }

    function allowText(allow) {
        return addDialog.allowText(allow)
    }

    ListModel { id: listModel }

    /* 整体载入：清空后按 rows 重建（allow 可为数组或逗号字符串）。不发 changed() */
    function loadRows(rows) {
        listModel.clear()
        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i]
            listModel.append({
                cidr: row.cidr,
                mappedCidr: row.mappedCidr || "",
                allow: root.normalizedAllow(row.allow).join(",")
            })
        }
    }

    /* 取出全部行：allow 还原成数组，与 ViewModel 侧表示一致 */
    function collectRows() {
        const rows = []
        for (let i = 0; i < listModel.count; ++i) {
            const item = listModel.get(i)
            rows.push({
                cidr: item.cidr,
                mappedCidr: item.mappedCidr || "",
                allow: root.normalizedAllow(item.allow)
            })
        }
        return rows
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
            rowHeight: root.rowHeight
            itemText: model.mappedCidr ? model.cidr + " -> " + model.mappedCidr : model.cidr
            itemSubtitle: qsTr("协议: ") + root.allowText(model.allow)

            onEditRequested: addDialog.openForEdit(index)
            onRemoveRequested: function(idx) {
                listModel.remove(idx)
                root.changed()
            }
        }
    }

    SwbButton {
        Layout.fillWidth: true
        variant: "ghost"
        size: "sm"
        text: qsTr("添加代理子网")
        textColor: appTheme.statusGreen
        onClicked: addDialog.openForAdd()
    }

    /* 添加/编辑对话框：模型注入 + 校验回执转发 */
    ProxyNetworkEditDialog {
        id: addDialog

        targetModel: listModel
        onEntryCommitted: root.changed()
        onInvalidEntry: function(msg) { root.duplicateDetected(msg) }
    }
}
