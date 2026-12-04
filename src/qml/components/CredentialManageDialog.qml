/*
 * 管理临时节点密钥对话框
 *
 * 五种视图状态互斥：list（凭证列表）/ fetching（取原密钥中）/ edit（新增或编辑表单）
 * / success（操作成功）/ error（操作失败）。状态由 viewState 单一驱动，界面只读
 * 派生的 inList / inForm / inResult / inError 布尔量，不再各处比较字符串。
 *
 * 数据分两处收敛：
 *   form   —— 表单模型（ID / 有效期 / ACL 组 / CIDR / 中继 / 复用 / 密钥）。
 *             控件只在用户编辑时把值推回 form，提交时只读 form，
 *             不再「控件值 + 属性值」两份手工同步。
 *   result —— 结果视图文案（标题 / 正文 / 凭证 ID / 密钥 / 过期时间）。
 *             每次展示前统一清空，避免上一次的密钥残留到文案视图。
 *
 * 注意 prepareEdit 复用 generate 流程取原密钥，因此 generateSucceeded 在
 * fetching 阶段属于「取到原密钥」而非「签发成功」，必须忽略。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

BinetDialog {
    id: root

    title: qsTr("管理临时节点密钥")
    preferredWidth: 560
    standardButtons: Dialog.NoButton

    Theme { id: appTheme }

    /* ================= 状态 ================= */

    /* 当前视图："list" / "fetching" / "edit" / "success" / "error" */
    property string viewState: "list"
    readonly property bool inList: root.viewState === "list"
    readonly property bool fetching: root.viewState === "fetching"
    readonly property bool inForm: root.viewState === "edit"
    readonly property bool inResult: root.viewState === "success"
    readonly property bool inError: root.viewState === "error"

    readonly property bool listing: CredentialViewModel.listing
    readonly property bool mutating: CredentialViewModel.mutating
    readonly property bool fetchingSecret: CredentialViewModel.fetchingSecret

    /* 目标实例：所有服务调用共用 */
    readonly property string instanceName: VpnRuntimeService.activeInstanceName

    /* 表单是否处于新增模式（true=签发新凭证：ID 可填可空、不展示密钥行） */
    property bool creating: false

    /* 待撤销的凭证 ID（确认对话框用） */
    property string revokeId: ""

    /* 有效期取值域：默认 1 小时，上限 30 天 */
    readonly property int defaultTtl: 3600
    readonly property int ttlCeiling: 2592000

    /* ================= 表单模型 ================= */

    QtObject {
        id: form

        property string credentialId: ""
        property double expiryUnix: 0
        property int ttl: root.defaultTtl
        property string groupsText: ""
        property string cidrsText: ""
        property bool allowRelay: false
        property bool reusable: true
        property string secret: ""
        property bool secretVisible: false

        /* 新增模式：回到签发默认值 */
        function resetForCreate() {
            credentialId = ""
            expiryUnix = 0
            ttl = root.defaultTtl
            groupsText = ""
            cidrsText = ""
            allowRelay = false
            reusable = true
            secret = ""
            secretVisible = false
        }

        /* 编辑模式：按列表行预填，有效期取剩余时长 */
        function loadFromRow(row) {
            credentialId = row.credentialId || ""
            expiryUnix = row.expiryUnix || 0
            ttl = root.ttlFromExpiry(expiryUnix)
            groupsText = (row.groups || []).join(", ")
            cidrsText = (row.allowedProxyCidrs || []).join(", ")
            allowRelay = row.allowRelay === true
            reusable = row.reusable !== false
            secret = ""
            secretVisible = false
        }
    }

    /* ================= 结果视图 ================= */

    QtObject {
        id: result

        property string title: ""
        property string text: ""
        property string credentialId: ""
        property string secret: ""
        property string expiryText: ""
    }

    function clearResult() {
        result.title = ""
        result.text = ""
        result.credentialId = ""
        result.secret = ""
        result.expiryText = ""
    }

    /* 失败：标题 + 原因（缺省文案统一在此） */
    function showError(title, message) {
        clearResult()
        result.title = title
        result.text = message || qsTr("未知错误")
        viewState = "error"
    }

    /* 成功但无需交付密钥（更新 / 撤销） */
    function showNotice(title, text) {
        clearResult()
        result.title = title
        result.text = text
        viewState = "success"
    }

    /* 签发成功：密钥仅本次展示，关闭后无法再次查看 */
    function showIssuedCredential(credentialId, secret, expiryText) {
        clearResult()
        result.credentialId = credentialId
        result.secret = secret
        result.expiryText = expiryText
        viewState = "success"
    }

    /* ================= 生命周期 ================= */

    onOpened: {
        root.creating = false
        root.clearResult()
        form.resetForCreate()
        root.syncFieldsFromForm()
        root.viewState = "list"
        root.refreshList()
    }

    /* ================= 查询 ================= */

    function refreshList() {
        CredentialViewModel.listCredentials(root.instanceName)
    }

    /* ================= 格式化 ================= */

    /* Unix 秒级时间戳 → 本地时间文案 */
    function formatExpiry(expiryUnix) {
        if (!expiryUnix || expiryUnix <= 0)
            return qsTr("未知")
        const local = Qt.formatDateTime(new Date(expiryUnix * 1000), "yyyy-MM-dd hh:mm:ss")
        return qsTr("%1（本地时间）").arg(local)
    }

    /* 授权约束摘要：组 / 中继 / 复用，空项不出现 */
    function formatConstraints(groups, allowRelay, reusable) {
        const parts = []
        if (groups && groups.length > 0)
            parts.push(qsTr("组：%1").arg(groups.join("、")))
        if (allowRelay)
            parts.push(qsTr("允许中继"))
        if (reusable)
            parts.push(qsTr("可复用"))
        return parts.join("  |  ")
    }

    /* 剩余有效秒数：向下取整到分钟，至少 1 秒；未设置过期则用默认值 */
    function ttlFromExpiry(expiryUnix) {
        if (!expiryUnix || expiryUnix <= 0)
            return root.defaultTtl
        const remain = Math.floor((expiryUnix - Date.now() / 1000) / 60) * 60
        return Math.max(1, Math.min(root.ttlCeiling, remain))
    }

    /* ================= 表单 ⇄ 控件 ================= */

    /*
     * form → 控件：仅在切换表单模式时调用一次。
     * 反方向（控件 → form）由各控件的编辑信号推送，因此不必双向绑定，
     * 也就不会因用户在控件上输入而破坏绑定。
     */
    function syncFieldsFromForm() {
        idField.text = form.credentialId
        ttlSpin.value = form.ttl
        groupsField.text = form.groupsText
        cidrsField.text = form.cidrsText
        allowRelayCheck.checked = form.allowRelay
        reusableCheck.checked = form.reusable
        secretField.text = form.secret
    }

    /* ================= 操作 ================= */

    function beginCreate() {
        root.creating = true
        form.resetForCreate()
        root.syncFieldsFromForm()
        root.viewState = "edit"
    }

    /* 编辑既有凭证：先取回原密钥，取到后才进入表单 */
    function beginEdit(row) {
        root.creating = false
        form.loadFromRow(row)
        root.syncFieldsFromForm()
        root.viewState = "fetching"
        CredentialViewModel.prepareEdit(root.instanceName, form.credentialId)
    }

    function beginRevoke(credentialId) {
        root.revokeId = credentialId || ""
        revokeConfirmDialog.open()
    }

    /*
     * 提交：新增走 generateCredential（服务端生成密钥），
     * 编辑走 upsertCredential（expiry = 当前时刻 + 有效期）
     */
    function submitEdit() {
        if (root.creating) {
            CredentialViewModel.generateCredential(
                root.instanceName, form.ttl, form.groupsText, form.allowRelay,
                form.cidrsText, form.credentialId, form.reusable)
            return
        }
        CredentialViewModel.upsertCredential(
            root.instanceName, form.credentialId, form.secret, form.groupsText,
            form.allowRelay, form.cidrsText,
            Math.floor(Date.now() / 1000) + form.ttl, form.reusable)
    }

    /* ================= 服务回执 ================= */

    Connections {
        target: CredentialViewModel

        // 取到原密钥：fetching → edit
        function onEditSecretReadyChanged() {
            if (root.fetching && CredentialViewModel.editSecretReady)
                root.viewState = "edit"
        }

        // 签发成功；fetching 阶段的成功属于「取回原密钥」，交给上一条处理
        function onGenerateSucceeded(credentialId, credentialSecret, expiryUnix) {
            if (root.fetching)
                return
            if (!root.inForm || !root.creating)
                return
            root.showIssuedCredential(credentialId || "", credentialSecret || "",
                                      root.formatExpiry(expiryUnix))
            root.refreshList()
        }

        // 取密钥失败（仅 admin 节点可自动获取）/ 签发失败
        function onGenerateFailed(message) {
            if (root.fetching)
                root.showError(qsTr("获取原密钥失败"), message)
            else if (root.inForm && root.creating)
                root.showError(qsTr("生成失败"), message)
        }

        function onListFailed(message) {
            if (root.inList)
                root.showError(qsTr("查询失败"), message)
        }

        function onUpsertSucceeded(changed) {
            root.showNotice(qsTr("更新成功"),
                            changed ? qsTr("凭证「%1」已更新。").arg(form.credentialId)
                                    : qsTr("凭证「%1」内容无变化。").arg(form.credentialId))
        }

        function onUpsertFailed(message) {
            root.showError(qsTr("更新失败"), message)
        }

        function onRevokedSucceeded(success) {
            root.showNotice(success ? qsTr("撤销成功") : qsTr("凭证不存在"),
                            success ? qsTr("凭证「%1」已撤销。").arg(root.revokeId)
                                    : qsTr("凭证「%1」不存在，可能已被撤销。").arg(root.revokeId))
        }

        function onRevokedFailed(message) {
            root.showError(qsTr("撤销失败"), message)
        }
    }

    /* ================= 撤销确认 ================= */

    SwbDialog {
        id: revokeConfirmDialog

        title: qsTr("撤销凭证")
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, root.width - 48)
        standardButtons: Dialog.Yes | Dialog.No

        SwbLabel {
            width: parent.width
            wrapMode: Text.WordWrap
            text: qsTr("确定撤销凭证「%1」吗？撤销后使用该凭证的节点将无法加入网络。").arg(root.revokeId)
            color: SwbTheme.foreground
        }

        onAccepted: CredentialViewModel.revokeCredential(root.instanceName, root.revokeId)
    }

    /* ================= 视图 ================= */

    contentItem: ColumnLayout {
        spacing: SwbTheme.spaceMd

        /* ---------- 视图 1：凭证列表 ---------- */
        ColumnLayout {
            visible: root.inList
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                Layout.fillWidth: true
                visible: root.instanceName !== ""
                text: qsTr("当前实例「%1」已签发的临时凭证。").arg(root.instanceName)
                font: FontHelper.smallFont
                color: SwbTheme.mutedForeground
                wrapMode: Text.WordWrap
            }

            SwbLabel {
                Layout.fillWidth: true
                visible: root.listing
                text: qsTr("加载中…")
                font: FontHelper.smallFont
                color: SwbTheme.mutedForeground
            }

            SwbLabel {
                Layout.fillWidth: true
                Layout.preferredHeight: 200
                visible: !root.listing && CredentialViewModel.credentialListModel.count === 0
                text: qsTr("暂无已签发的临时凭证")
                font.pixelSize: 18
                color: SwbTheme.mutedForeground
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            SwbScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 260
                visible: !root.listing && CredentialViewModel.credentialListModel.count > 0
                clip: true

                ListView {
                    id: credentialListView

                    model: CredentialViewModel.credentialListModel
                    spacing: 6

                    delegate: Card {
                        width: credentialListView.width
                        contentSpacing: 4

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            // 凭证 ID + 过期时间
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                SwbLabel {
                                    Layout.fillWidth: true
                                    text: credentialId || ""
                                    font.bold: true
                                    font.family: "monospace"
                                    color: SwbTheme.foreground
                                    elide: Text.ElideMiddle
                                }

                                SwbLabel {
                                    text: qsTr("过期：%1").arg(root.formatExpiry(expiryUnix))
                                    font: FontHelper.smallFont
                                    color: SwbTheme.mutedForeground
                                }
                            }

                            // 公钥指纹（有才显示）
                            SwbLabel {
                                Layout.fillWidth: true
                                visible: (publicKeyFingerprint || "") !== ""
                                text: qsTr("指纹：%1").arg(publicKeyFingerprint || "")
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: SwbTheme.mutedForeground
                                elide: Text.ElideMiddle
                            }

                            // 授权约束摘要 + 行内操作
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                SwbLabel {
                                    Layout.fillWidth: true
                                    text: root.formatConstraints(groups, allowRelay, reusable)
                                    font: FontHelper.smallFont
                                    color: SwbTheme.mutedForeground
                                    elide: Text.ElideRight
                                }

                                SwbButton {
                                    size: "sm"
                                    variant: "outline"
                                    text: qsTr("编辑")
                                    enabled: !root.mutating
                                    onClicked: root.beginEdit({
                                        credentialId: credentialId,
                                        expiryUnix: expiryUnix,
                                        groups: groups,
                                        allowRelay: allowRelay,
                                        allowedProxyCidrs: allowedProxyCidrs,
                                        reusable: reusable
                                    })
                                }

                                SwbButton {
                                    size: "sm"
                                    variant: "destructive"
                                    text: qsTr("撤销")
                                    enabled: !root.mutating
                                    onClicked: root.beginRevoke(credentialId)
                                }
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                Item { Layout.fillWidth: true }

                SwbButton {
                    text: qsTr("新增临时节点密钥")
                    enabled: !root.listing && !root.mutating
                    onClicked: root.beginCreate()
                }
                SwbButton {
                    variant: "outline"
                    text: qsTr("刷新")
                    enabled: !root.listing && !root.mutating
                    onClicked: root.refreshList()
                }
                SwbButton {
                    variant: "outline"
                    text: qsTr("关闭")
                    enabled: !root.mutating
                    onClicked: root.close()
                }
            }
        }

        /* ---------- 视图：取原密钥中 ---------- */
        SwbLabel {
            Layout.fillWidth: true
            Layout.preferredHeight: 160
            visible: root.fetching
            text: qsTr("正在获取原密钥…")
            color: SwbTheme.mutedForeground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        /* ---------- 视图 2：新增 / 编辑表单 ---------- */
        ColumnLayout {
            visible: root.inForm
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                Layout.fillWidth: true
                text: root.creating ? qsTr("新增临时节点密钥") : qsTr("编辑凭证")
                font.bold: true
                color: SwbTheme.foreground
            }

            // 凭证 ID：新增可填（留空由服务端生成），编辑只读
            BinetFormRow {
                Layout.fillWidth: true
                label: qsTr("凭证 ID")

                SwbTextField {
                    id: idField

                    Layout.fillWidth: true
                    readOnly: !root.creating
                    selectByMouse: true
                    placeholderText: root.creating ? qsTr("留空则由服务端自动生成") : ""
                    onTextEdited: form.credentialId = text
                }
            }

            // 密钥内容：仅编辑模式。已自动取回原密钥，留空即沿用
            ColumnLayout {
                Layout.fillWidth: true
                visible: !root.creating
                spacing: 4

                SwbLabel {
                    text: qsTr("密钥（credential_secret）")
                    color: SwbTheme.mutedForeground
                }

                Item {
                    Layout.fillWidth: true
                    implicitHeight: secretField.implicitHeight

                    SwbTextField {
                        id: secretField

                        anchors.fill: parent
                        rightPadding: secretToggle.implicitWidth + 8
                        placeholderText: CredentialViewModel.editSecretReady
                            ? qsTr("留空使用原密钥")
                            : qsTr("正在获取原密钥…")
                        selectByMouse: true
                        font.family: "monospace"
                        echoMode: form.secretVisible ? TextInput.Normal : TextInput.Password
                        onTextEdited: form.secret = text
                    }

                    BinetIconButton {
                        id: secretToggle

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        source: form.secretVisible ? "qrc:/icons/eye-slash.svg" : "qrc:/icons/eye.svg"
                        onClicked: form.secretVisible = !form.secretVisible
                    }
                }
            }

            // 有效期（秒）：提交时 expiry = 当前时刻 + 该值
            BinetFormRow {
                Layout.fillWidth: true
                label: qsTr("有效期（秒）")

                SwbSpinBox {
                    id: ttlSpin

                    Layout.fillWidth: true
                    from: 1
                    to: root.ttlCeiling
                    onValueModified: form.ttl = value
                }
            }

            BinetFormRow {
                Layout.fillWidth: true
                label: qsTr("ACL 组")

                SwbTextField {
                    id: groupsField

                    Layout.fillWidth: true
                    selectByMouse: true
                    placeholderText: qsTr("逗号分隔，可留空")
                    onTextEdited: form.groupsText = text
                }
            }

            BinetFormRow {
                Layout.fillWidth: true
                label: qsTr("允许代理 CIDR")

                SwbTextField {
                    id: cidrsField

                    Layout.fillWidth: true
                    selectByMouse: true
                    placeholderText: qsTr("逗号分隔，可留空")
                    onTextEdited: form.cidrsText = text
                }
            }

            // 两个勾选框分行：英文文案较长，横排会溢出
            SwbCheckBox {
                id: allowRelayCheck

                text: qsTr("允许通过该凭证节点中继数据")
                onToggled: form.allowRelay = checked
            }

            SwbCheckBox {
                id: reusableCheck

                text: qsTr("允许多个节点并发复用该凭证")
                onToggled: form.reusable = checked
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                Item { Layout.fillWidth: true }

                SwbButton {
                    variant: "outline"
                    text: qsTr("返回")
                    enabled: !root.mutating
                    onClicked: root.viewState = "list"
                }

                SwbButton {
                    text: root.creating
                          ? (root.mutating ? qsTr("生成中…") : qsTr("生成"))
                          : (root.mutating ? qsTr("保存中…") : qsTr("保存"))
                    enabled: !root.mutating && !root.fetchingSecret
                             && (root.creating || form.credentialId !== "")
                    onClicked: root.submitEdit()
                }
            }
        }

        /* ---------- 视图 3：操作成功 ---------- */
        ColumnLayout {
            visible: root.inResult
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            // 签发结果：密钥仅本次展示
            ColumnLayout {
                Layout.fillWidth: true
                visible: result.secret !== ""
                spacing: SwbTheme.spaceSm

                SwbLabel {
                    Layout.fillWidth: true
                    text: qsTr("关闭本页面后密钥将不再显示，请妥善保管")
                    font.bold: true
                    color: appTheme.statusRed
                    wrapMode: Text.WordWrap
                }

                SwbLabel {
                    Layout.fillWidth: true
                    text: qsTr("临时凭证生成成功，复制密钥分发给其他节点即可临时加入网络：")
                    color: SwbTheme.foreground
                    wrapMode: Text.WordWrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: result.credentialId !== ""

                    SwbLabel {
                        text: qsTr("凭证 ID")
                        color: SwbTheme.mutedForeground
                    }
                    SwbLabel {
                        Layout.fillWidth: true
                        text: result.credentialId
                        font.family: "monospace"
                        color: SwbTheme.foreground
                        elide: Text.ElideMiddle
                    }
                }

                SwbLabel {
                    Layout.fillWidth: true
                    text: qsTr("密钥（credential_secret）")
                    color: SwbTheme.mutedForeground
                }

                SwbTextField {
                    id: secretResultArea

                    Layout.fillWidth: true
                    text: result.secret
                    readOnly: true
                    selectByMouse: true
                    font.family: "monospace"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: SwbTheme.spaceSm

                    SwbButton {
                        text: qsTr("复制密钥")
                        onClicked: {
                            secretResultArea.selectAll()
                            secretResultArea.copy()
                            copyResultHint.visible = true
                            copyResultHintTimer.restart()
                        }
                    }

                    SwbLabel {
                        id: copyResultHint

                        visible: false
                        text: qsTr("已复制到剪贴板")
                        color: appTheme.statusGreen
                        font: FontHelper.smallFont
                    }

                    Timer {
                        id: copyResultHintTimer
                        interval: 2000
                        onTriggered: copyResultHint.visible = false
                    }

                    Item { Layout.fillWidth: true }

                    SwbLabel {
                        text: qsTr("过期时间：%1").arg(result.expiryText)
                        font: FontHelper.smallFont
                        color: SwbTheme.mutedForeground
                    }
                }
            }

            // 更新 / 撤销等无密钥的结果文案
            SwbLabel {
                Layout.fillWidth: true
                visible: result.secret === ""
                text: result.title
                font.bold: true
                color: appTheme.statusGreen
            }

            SwbLabel {
                Layout.fillWidth: true
                visible: result.secret === ""
                text: result.text
                color: SwbTheme.foreground
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                Item { Layout.fillWidth: true }

                SwbButton {
                    text: qsTr("完成")
                    onClicked: root.close()
                }
            }
        }

        /* ---------- 视图 4：操作失败 ---------- */
        ColumnLayout {
            visible: root.inError
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                Layout.fillWidth: true
                text: result.title
                font.bold: true
                color: appTheme.statusRed
            }

            SwbLabel {
                Layout.fillWidth: true
                text: result.text
                color: SwbTheme.foreground
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                Item { Layout.fillWidth: true }

                SwbButton {
                    variant: "outline"
                    text: qsTr("返回")
                    onClicked: root.viewState = "list"
                }
            }
        }
    }
}
