/*
 * 代理子网列表编辑器
 *
 * 每项是 cidr + mappedCidr + allow（允许协议）。allow 在 ListModel 里以逗号字符串
 * 存储——Qt6 ListModel 的数组角色经 get/setProperty 读写并不可靠——对外仍兼容数组入参。
 * 行渲染走通用的 EditableListItem（双行：网段 + 协议），本组件只负责数据与对话框。
 *
 * 写入前做三重校验：CIDR 非空、协议至少选一项、CIDR 不与既有项重复。
 * 问题不直接弹窗，而是发 duplicateDetected(msg)，交由页面统一提示。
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

    /* 支持的协议，顺序即对话框内复选框顺序 */
    readonly property var protocols: ["tcp", "udp", "icmp"]

    spacing: SwbTheme.spaceXs

    Theme { id: appTheme }

    /* allow 归一化：过滤未知协议与重复项；空结果按「全选」处理 */
    function normalizedAllow(allow) {
        const raw = Array.isArray(allow) ? allow : (allow ? String(allow).split(",") : [])
        const picked = []
        for (let i = 0; i < raw.length; ++i) {
            const protocol = raw[i]
            if (root.protocols.indexOf(protocol) !== -1 && picked.indexOf(protocol) === -1)
                picked.push(protocol)
        }
        return picked.length > 0 ? picked : root.protocols
    }

    function allowText(allow) {
        return root.normalizedAllow(allow).join(", ")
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

    /* 添加/编辑对话框：editingIndex 区分模式（-1 添加，>=0 编辑） */
    BinetDialog {
        id: addDialog

        title: editingIndex >= 0 ? qsTr("编辑代理子网") : qsTr("添加代理子网")
        preferredWidth: 420

        property int editingIndex: -1

        /* 协议复选框：顺序与 root.protocols 一致 */
        readonly property var protocolChecks: [tcpCheck, udpCheck, icmpCheck]

        function openForAdd() {
            editingIndex = -1
            cidrField.text = ""
            mappedCidrField.text = ""
            setAllowChecked(root.protocols)
            open()
        }

        function openForEdit(idx) {
            editingIndex = idx
            const item = listModel.get(idx)
            cidrField.text = item.cidr
            mappedCidrField.text = item.mappedCidr || ""
            setAllowChecked(root.normalizedAllow(item.allow))
            open()
        }

        /* 按协议清单同步复选框状态 */
        function setAllowChecked(allow) {
            for (let i = 0; i < protocolChecks.length; ++i)
                protocolChecks[i].checked = allow.indexOf(protocolChecks[i].text) !== -1
        }

        /* 当前勾选的协议 */
        function checkedProtocols() {
            const picked = []
            for (let i = 0; i < protocolChecks.length; ++i) {
                if (protocolChecks[i].checked)
                    picked.push(protocolChecks[i].text)
            }
            return picked
        }

        /* 提交：CIDR 非空 → 协议至少一项 → CIDR 去重（编辑时排除自身）→ 原位更新或追加 */
        function submit() {
            const cidr = cidrField.text.trim()
            if (!cidr)
                return

            const allow = checkedProtocols()
            if (allow.length === 0) {
                root.duplicateDetected(qsTr("代理协议至少选择一项"))
                return
            }

            for (let i = 0; i < listModel.count; ++i) {
                if (i !== editingIndex && listModel.get(i).cidr === cidr) {
                    root.duplicateDetected(qsTr("子网代理 CIDR 已存在"))
                    return
                }
            }

            const entry = {
                cidr: cidr,
                mappedCidr: mappedCidrField.text.trim(),
                allow: allow.join(",")
            }
            if (editingIndex >= 0)
                listModel.set(editingIndex, entry)
            else
                listModel.append(entry)

            editingIndex = -1
            root.changed()
            close()
        }

        ColumnLayout {
            width: parent ? parent.width : 360
            spacing: SwbTheme.spaceSm

            SwbLabel { text: qsTr("CIDR（必填）") }

            SwbTextField {
                id: cidrField

                Layout.fillWidth: true
                placeholderText: "192.168.1.0/24"
                onAccepted: addDialog.submit()
            }

            SwbLabel { text: qsTr("映射网段（选填）") }

            SwbTextField {
                id: mappedCidrField

                Layout.fillWidth: true
                placeholderText: "192.168.10.0/24"
                onAccepted: addDialog.submit()
            }

            SwbLabel { text: qsTr("允许协议") }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                SwbCheckBox { id: tcpCheck; text: "tcp"; checked: true }
                SwbCheckBox { id: udpCheck; text: "udp"; checked: true }
                SwbCheckBox { id: icmpCheck; text: "icmp"; checked: true }
            }
        }

        footer: DialogButtonBox {
            spacing: SwbTheme.spaceSm
            leftPadding: SwbTheme.spaceLg
            rightPadding: SwbTheme.spaceLg
            topPadding: SwbTheme.spaceSm
            bottomPadding: SwbTheme.spaceMd

            SwbButton {
                variant: "outline"
                text: qsTr("取消")
                onClicked: addDialog.close()
            }

            SwbButton {
                text: addDialog.editingIndex >= 0 ? qsTr("保存") : qsTr("添加")
                onClicked: addDialog.submit()
            }
        }

        onOpened: {
            cidrField.forceActiveFocus()
            cidrField.selectAll()
        }
    }
}
