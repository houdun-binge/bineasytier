/*
 * 凭证编辑表单
 *
 * 新增与编辑共用一套字段，差别只在三处：凭证 ID 是否可填、密钥行是否出现、
 * 提交走签发还是更新。这三个差异由 creating 一处派生，控件不再各自判断。
 *
 * 状态只存一份：draft 是唯一真相，控件在用户编辑时把值推回 draft，
 * 切换模式时用 _syncFields() 反向刷一次。不做双向绑定 —— TextField 的 text
 * 被用户输入改写后绑定即失效，双向绑定只会留下「有时生效有时不生效」的坑。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    /// 新增模式：true 表示签发新凭证
    property bool creating: true
    /// 提交中
    property bool busy: false
    /// 编辑模式下原密钥是否已取回（决定占位文案与可否提交）
    property bool secretReady: false

    /// 有效期上限与默认值（秒）
    property int ttlCeiling: 2592000
    property int defaultTtl: 3600

    /// 请求提交，payload 为 generate / upsert 所需的全部字段
    signal submitRequested(var payload)
    signal backRequested()

    readonly property string credentialId: draft.credentialId
    readonly property bool canSubmit: !root.busy && (root.creating || root.secretReady)
                                       && (root.creating || draft.credentialId !== "")

    spacing: BinEasytierTheme.spaceSm

    QtObject {
        id: draft

        property string credentialId: ""
        property int ttl: root.defaultTtl
        property string groupsText: ""
        property string cidrsText: ""
        property bool allowRelay: false
        property bool reusable: true
        property string secret: ""
        property bool secretVisible: false
    }

    /* 新增：回到签发默认值 */
    function reset() {
        draft.credentialId = ""
        draft.ttl = root.defaultTtl
        draft.groupsText = ""
        draft.cidrsText = ""
        draft.allowRelay = false
        draft.reusable = true
        draft.secret = ""
        draft.secretVisible = false
    }

    /* 进入新增模式 */
    function beginCreate() {
        root.creating = true
        root.reset()
        root._syncFields()
    }

    /* 进入编辑模式：按列表行预填，有效期取剩余时长 */
    function beginEdit(row) {
        root.creating = false
        draft.credentialId = row.credentialId || ""
        draft.ttl = root._ttlFromExpiry(row.expiryUnix || 0)
        draft.groupsText = (row.groups || []).join(", ")
        draft.cidrsText = (row.allowedProxyCidrs || []).join(", ")
        draft.allowRelay = row.allowRelay === true
        draft.reusable = row.reusable !== false
        draft.secret = ""
        draft.secretVisible = false
        root._syncFields()
    }

    /* 提交载荷：签发与更新都只读这一份 */
    function payload() {
        return {
            "credentialId": draft.credentialId,
            "ttl": draft.ttl,
            "groupsText": draft.groupsText,
            "cidrsText": draft.cidrsText,
            "allowRelay": draft.allowRelay,
            "reusable": draft.reusable,
            "secret": draft.secret
        }
    }

    /* 剩余有效秒数：向下取整到分钟，至少 1 秒；无过期时间则用默认值 */
    function _ttlFromExpiry(expiryUnix) {
        if (!expiryUnix || expiryUnix <= 0)
            return root.defaultTtl
        const remain = Math.floor((expiryUnix - Date.now() / 1000) / 60) * 60
        return Math.max(1, Math.min(root.ttlCeiling, remain))
    }

    /* draft → 控件：只在切换模式时调用，其余时刻由控件单向推回 draft */
    function _syncFields() {
        idField.text = draft.credentialId
        ttlSpin.value = draft.ttl
        groupsField.text = draft.groupsText
        cidrsField.text = draft.cidrsText
        allowRelayCheck.checked = draft.allowRelay
        reusableCheck.checked = draft.reusable
        secretField.text = draft.secret
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        text: root.creating ? qsTr("新增临时节点密钥") : qsTr("编辑凭证")
        font.bold: true
        color: BinEasytierTheme.foreground
    }

    // 凭证 ID：新增可填（留空由服务端生成），编辑只读
    BinEasytierFormRow {
        Layout.fillWidth: true
        label: qsTr("凭证 ID")

        BinEasytierTextField {
            id: idField

            Layout.fillWidth: true
            readOnly: !root.creating
            selectByMouse: true
            placeholderText: root.creating ? qsTr("留空则由服务端自动生成") : ""
            onTextEdited: draft.credentialId = text
        }
    }

    // 密钥内容：仅编辑模式。已自动取回原密钥，留空即沿用
    BinEasytierFormRow {
        Layout.fillWidth: true
        visible: !root.creating
        label: qsTr("密钥")

        Item {
            Layout.fillWidth: true
            implicitHeight: secretField.implicitHeight

            BinEasytierTextField {
                id: secretField

                anchors.fill: parent
                rightPadding: secretToggle.width + BinEasytierTheme.spaceSm
                placeholderText: root.secretReady
                                 ? qsTr("留空使用原密钥")
                                 : qsTr("正在获取原密钥…")
                selectByMouse: true
                font.family: "monospace"
                echoMode: draft.secretVisible ? TextInput.Normal : TextInput.Password
                onTextEdited: draft.secret = text
            }

            BinEasytierIconButton {
                id: secretToggle

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                source: draft.secretVisible ? "qrc:/icons/eye-slash.svg" : "qrc:/icons/eye.svg"
                tint: BinEasytierTheme.mutedForeground
                dimension: 30
                onClicked: draft.secretVisible = !draft.secretVisible
            }
        }
    }

    // 有效期（秒）：提交时 expiry = 当前时刻 + 该值
    BinEasytierFormRow {
        Layout.fillWidth: true
        label: qsTr("有效期（秒）")

        BinEasytierSpinBox {
            id: ttlSpin

            Layout.fillWidth: true
            from: 1
            to: root.ttlCeiling
            onValueModified: draft.ttl = value
        }
    }

    BinEasytierFormRow {
        Layout.fillWidth: true
        label: qsTr("ACL 组")

        BinEasytierTextField {
            id: groupsField

            Layout.fillWidth: true
            selectByMouse: true
            placeholderText: qsTr("逗号分隔，可留空")
            onTextEdited: draft.groupsText = text
        }
    }

    BinEasytierFormRow {
        Layout.fillWidth: true
        label: qsTr("允许代理 CIDR")

        BinEasytierTextField {
            id: cidrsField

            Layout.fillWidth: true
            selectByMouse: true
            placeholderText: qsTr("逗号分隔，可留空")
            onTextEdited: draft.cidrsText = text
        }
    }

    // 两个勾选框分行：文案较长，横排会溢出
    BinEasytierCheckBox {
        id: allowRelayCheck

        text: qsTr("允许通过该凭证节点中继数据")
        onToggled: draft.allowRelay = checked
    }

    BinEasytierCheckBox {
        id: reusableCheck

        text: qsTr("允许多个节点并发复用该凭证")
        onToggled: draft.reusable = checked
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: BinEasytierTheme.spaceSm

        Item { Layout.fillWidth: true }

        BinEasytierButton {
            variant: "outline"
            text: qsTr("返回")
            enabled: !root.busy
            onClicked: root.backRequested()
        }

        BinEasytierButton {
            text: root.creating ? (root.busy ? qsTr("生成中…") : qsTr("生成"))
                                : (root.busy ? qsTr("保存中…") : qsTr("保存"))
            enabled: root.canSubmit
            onClicked: root.submitRequested(root.payload())
        }
    }
}
