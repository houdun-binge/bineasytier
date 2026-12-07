/*
 * 凭证列表行
 *
 * 一条临时凭证的只读展示：ID + 过期时间 / 公钥指纹 / 约束摘要 + 行内操作。
 * 作为 ListView 的 delegate，角色由 CredentialListModel 注入；过期与约束文案
 * 在本组件内成文，页面层只负责把用户意图转成服务调用。
 *
 * 编辑所需的完整字段由 toFormData() 一次性打包上交，避免页面从 delegate
 * 作用域里逐个取角色值 —— 那样一旦模型加字段就要同步改页面。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Card {
    id: row

    required property string credentialId
    required property double expiryUnix
    required property var groups
    required property bool allowRelay
    required property bool reusable
    required property var allowedProxyCidrs
    required property string publicKeyFingerprint

    /// 提交中：行内操作统一禁用，防止同一凭证被并发改写
    property bool busy: false

    /// 请求编辑（携带表单初值）
    signal editRequested(var data)
    /// 请求撤销（仅凭证 ID）
    signal revokeRequested(string credentialId)

    width: ListView.view ? ListView.view.width : implicitWidth
    density: "tight"
    contentSpacing: 4

    /// 授权约束摘要：只列出实际生效的项，空项不占位
    readonly property string constraintText: {
        const parts = []
        if (row.groups && row.groups.length > 0)
            parts.push(qsTr("组：%1").arg(row.groups.join("、")))
        if (row.allowRelay)
            parts.push(qsTr("允许中继"))
        if (row.reusable)
            parts.push(qsTr("可复用"))
        return parts.join("  |  ")
    }

    readonly property string fingerprint: row.publicKeyFingerprint || ""

    /* 编辑表单初值：字段名与 CredentialFormView.beginEdit 的约定一致 */
    function toFormData() {
        return {
            "credentialId": row.credentialId,
            "expiryUnix": row.expiryUnix,
            "groups": row.groups,
            "allowRelay": row.allowRelay,
            "allowedProxyCidrs": row.allowedProxyCidrs,
            "reusable": row.reusable
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            BinEasytierLabel {
                Layout.fillWidth: true
                text: row.credentialId
                font.bold: true
                font.family: "monospace"
                color: BinEasytierTheme.foreground
                elide: Text.ElideMiddle
            }

            BinEasytierLabel {
                text: qsTr("过期：%1").arg(BinEasytierFormat.dateTime(row.expiryUnix))
                font: FontHelper.smallFont
                color: BinEasytierTheme.mutedForeground
            }
        }

        BinEasytierLabel {
            Layout.fillWidth: true
            visible: row.fingerprint !== ""
            text: qsTr("指纹：%1").arg(row.fingerprint)
            font.family: "monospace"
            font.pixelSize: 11
            color: BinEasytierTheme.mutedForeground
            elide: Text.ElideMiddle
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            BinEasytierLabel {
                Layout.fillWidth: true
                text: row.constraintText
                font: FontHelper.smallFont
                color: BinEasytierTheme.mutedForeground
                elide: Text.ElideRight
            }

            BinEasytierButton {
                size: "sm"
                variant: "outline"
                text: qsTr("编辑")
                enabled: !row.busy
                onClicked: row.editRequested(row.toFormData())
            }

            BinEasytierButton {
                size: "sm"
                variant: "destructive"
                text: qsTr("撤销")
                enabled: !row.busy
                onClicked: row.revokeRequested(row.credentialId)
            }
        }
    }
}
