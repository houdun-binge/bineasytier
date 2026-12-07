/*
 * 代理子网编辑对话框
 *
 * 添加/编辑共用：editingIndex 区分模式（-1 添加，>=0 编辑）。
 * 目标列表通过 targetModel 注入；协议清单、allow 归一化与文案在此统一维护。
 *
 * 写入前做三重校验：CIDR 非空、协议至少选一项、CIDR 不与既有项重复。
 * 校验不过发 invalidEntry(msg) 交上层提示；写入成功发 entryCommitted()。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    title: dialog.editingIndex >= 0 ? qsTr("编辑代理子网") : qsTr("添加代理子网")
    preferredWidth: 420

    /* 被编辑的 ListModel（每项含 cidr / mappedCidr / allow） */
    property var targetModel: null

    /* 支持的协议，顺序即复选框顺序 */
    readonly property var protocols: ["tcp", "udp", "icmp"]

    /* 写入成功（追加或原位更新） */
    signal entryCommitted()
    /* 校验未通过，参数为提示文案 */
    signal invalidEntry(string msg)

    property int editingIndex: -1

    /* 协议复选框：顺序与 protocols 一致 */
    readonly property var protocolChecks: [tcpCheck, udpCheck, icmpCheck]

    /* allow 归一化：过滤未知协议与重复项；空结果按「全选」处理 */
    function normalizedAllow(allow) {
        const raw = Array.isArray(allow) ? allow : (allow ? String(allow).split(",") : [])
        const picked = []
        for (let i = 0; i < raw.length; ++i) {
            const protocol = raw[i]
            if (dialog.protocols.indexOf(protocol) !== -1 && picked.indexOf(protocol) === -1)
                picked.push(protocol)
        }
        return picked.length > 0 ? picked : dialog.protocols
    }

    function allowText(allow) {
        return dialog.normalizedAllow(allow).join(", ")
    }

    function openForAdd() {
        dialog.editingIndex = -1
        cidrField.text = ""
        mappedCidrField.text = ""
        dialog.setAllowChecked(dialog.protocols)
        dialog.open()
    }

    function openForEdit(idx) {
        dialog.editingIndex = idx
        const item = dialog.targetModel.get(idx)
        cidrField.text = item.cidr
        mappedCidrField.text = item.mappedCidr || ""
        dialog.setAllowChecked(dialog.normalizedAllow(item.allow))
        dialog.open()
    }

    /* 按协议清单同步复选框状态 */
    function setAllowChecked(allow) {
        for (let i = 0; i < dialog.protocolChecks.length; ++i)
            dialog.protocolChecks[i].checked = allow.indexOf(dialog.protocolChecks[i].text) !== -1
    }

    /* 当前勾选的协议 */
    function checkedProtocols() {
        const picked = []
        for (let i = 0; i < dialog.protocolChecks.length; ++i) {
            if (dialog.protocolChecks[i].checked)
                picked.push(dialog.protocolChecks[i].text)
        }
        return picked
    }

    /* 提交：CIDR 非空 → 协议至少一项 → CIDR 去重（编辑时排除自身）→ 原位更新或追加 */
    function submit() {
        const cidr = cidrField.text.trim()
        if (!cidr)
            return

        const allow = dialog.checkedProtocols()
        if (allow.length === 0) {
            dialog.invalidEntry(qsTr("代理协议至少选择一项"))
            return
        }

        const model = dialog.targetModel
        for (let i = 0; i < model.count; ++i) {
            if (i !== dialog.editingIndex && model.get(i).cidr === cidr) {
                dialog.invalidEntry(qsTr("子网代理 CIDR 已存在"))
                return
            }
        }

        const entry = {
            cidr: cidr,
            mappedCidr: mappedCidrField.text.trim(),
            allow: allow.join(",")
        }
        if (dialog.editingIndex >= 0)
            model.set(dialog.editingIndex, entry)
        else
            model.append(entry)

        dialog.editingIndex = -1
        dialog.entryCommitted()
        dialog.close()
    }

    ColumnLayout {
        width: parent ? parent.width : 360
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel { text: qsTr("CIDR（必填）") }

        BinEasytierTextField {
            id: cidrField

            Layout.fillWidth: true
            placeholderText: "192.168.1.0/24"
            onAccepted: dialog.submit()
        }

        BinEasytierLabel { text: qsTr("映射网段（选填）") }

        BinEasytierTextField {
            id: mappedCidrField

            Layout.fillWidth: true
            placeholderText: "192.168.10.0/24"
            onAccepted: dialog.submit()
        }

        BinEasytierLabel { text: qsTr("允许协议") }

        RowLayout {
            Layout.fillWidth: true
            spacing: BinEasytierTheme.spaceSm

            BinEasytierCheckBox { id: tcpCheck; text: "tcp"; checked: true }
            BinEasytierCheckBox { id: udpCheck; text: "udp"; checked: true }
            BinEasytierCheckBox { id: icmpCheck; text: "icmp"; checked: true }
        }
    }

    footer: DialogButtonBox {
        spacing: BinEasytierTheme.spaceSm
        leftPadding: BinEasytierTheme.spaceLg
        rightPadding: BinEasytierTheme.spaceLg
        topPadding: BinEasytierTheme.spaceSm
        bottomPadding: BinEasytierTheme.spaceMd

        BinEasytierButton {
            variant: "outline"
            text: qsTr("取消")
            onClicked: dialog.close()
        }

        BinEasytierButton {
            text: dialog.editingIndex >= 0 ? qsTr("保存") : qsTr("添加")
            onClicked: dialog.submit()
        }
    }

    onOpened: {
        cidrField.forceActiveFocus()
        cidrField.selectAll()
    }
}
