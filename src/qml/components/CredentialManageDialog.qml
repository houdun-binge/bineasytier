/*
 * 管理临时节点密钥对话框
 *
 * 五种视图状态互斥：list（凭证列表）/ fetching（取原密钥中）/ edit（新增或编辑表单）
 * / success（操作成功）/ error（操作失败）。状态由 viewState 单一驱动，界面只读
 * 派生的 inList / inForm / inResult / inError 布尔量，不再各处比较字符串。
 *
 * 界面本身已按视图拆成三个组件（CredentialListView / CredentialFormView /
 * CredentialOutcomeView），本文件只留三件事：状态迁移、服务调用、回执分派。
 * 表单草稿归 CredentialFormView 所有，本文件不再持有任何字段副本。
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
    readonly property bool secretReady: CredentialViewModel.editSecretReady

    /* 表单处于新增模式：归表单草稿所有，这里只做只读透传 */
    readonly property bool creating: formView.creating

    /* 目标实例：所有服务调用共用 */
    readonly property string instanceName: VpnRuntimeService.activeInstanceName

    /* 正在提交的凭证 ID：更新成功文案用，避免回头读表单 */
    property string pendingId: ""

    /* 待撤销的凭证 ID（确认对话框用） */
    property string revokeId: ""

    /* 有效期取值域：默认 1 小时，上限 30 天 */
    readonly property int defaultTtl: 3600
    readonly property int ttlCeiling: 2592000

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
        root.clearResult()
        result.title = title
        result.text = message || qsTr("未知错误")
        root.viewState = "error"
    }

    /* 成功但无需交付密钥（更新 / 撤销） */
    function showNotice(title, text) {
        root.clearResult()
        result.title = title
        result.text = text
        root.viewState = "success"
    }

    /* 签发成功：密钥仅本次展示，关闭后无法再次查看 */
    function showIssuedCredential(credentialId, secret, expiryUnix) {
        root.clearResult()
        result.credentialId = credentialId
        result.secret = secret
        result.expiryText = BinetFormat.dateTime(expiryUnix)
        root.viewState = "success"
    }

    /* ================= 生命周期 ================= */

    onOpened: {
        root.pendingId = ""
        root.clearResult()
        formView.reset()
        root.viewState = "list"
        root.refreshList()
    }

    /* ================= 操作 ================= */

    function refreshList() {
        CredentialViewModel.listCredentials(root.instanceName)
    }

    /* 新增：重置草稿后进入表单 */
    function beginCreate() {
        formView.beginCreate()
        root.viewState = "edit"
    }

    /* 编辑既有凭证：先取回原密钥，取到后才进入表单 */
    function beginEdit(row) {
        formView.beginEdit(row)
        root.viewState = "fetching"
        CredentialViewModel.prepareEdit(root.instanceName, formView.credentialId)
    }

    function beginRevoke(credentialId) {
        root.revokeId = credentialId || ""
        revokeConfirmDialog.open()
    }

    /*
     * 提交：新增走 generateCredential（服务端生成密钥），
     * 编辑走 upsertCredential（expiry = 当前时刻 + 有效期）
     */
    function submitEdit(payload) {
        root.pendingId = payload.credentialId
        if (formView.creating) {
            CredentialViewModel.generateCredential(
                root.instanceName, payload.ttl, payload.groupsText, payload.allowRelay,
                payload.cidrsText, payload.credentialId, payload.reusable)
            return
        }
        CredentialViewModel.upsertCredential(
            root.instanceName, payload.credentialId, payload.secret, payload.groupsText,
            payload.allowRelay, payload.cidrsText,
            Math.floor(Date.now() / 1000) + payload.ttl, payload.reusable)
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
            if (!root.inForm || !formView.creating)
                return
            root.showIssuedCredential(credentialId || "", credentialSecret || "", expiryUnix)
            root.refreshList()
        }

        // 取密钥失败（仅 admin 节点可自动获取）/ 签发失败
        function onGenerateFailed(message) {
            if (root.fetching)
                root.showError(qsTr("获取原密钥失败"), message)
            else if (root.inForm && formView.creating)
                root.showError(qsTr("生成失败"), message)
        }

        function onListFailed(message) {
            if (root.inList)
                root.showError(qsTr("查询失败"), message)
        }

        function onUpsertSucceeded(changed) {
            root.showNotice(qsTr("更新成功"),
                            changed ? qsTr("凭证「%1」已更新。").arg(root.pendingId)
                                    : qsTr("凭证「%1」内容无变化。").arg(root.pendingId))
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

        CredentialListView {
            Layout.fillWidth: true
            visible: root.inList
            listModel: CredentialViewModel.credentialListModel
            instanceName: root.instanceName
            listing: root.listing
            busy: root.mutating
            onEditRequested: (data) => root.beginEdit(data)
            onRevokeRequested: (credentialId) => root.beginRevoke(credentialId)
            onCreateRequested: root.beginCreate()
            onRefreshRequested: root.refreshList()
            onCloseRequested: root.close()
        }

        SwbLabel {
            Layout.fillWidth: true
            Layout.preferredHeight: 160
            visible: root.fetching
            text: qsTr("正在获取原密钥…")
            color: SwbTheme.mutedForeground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        CredentialFormView {
            id: formView

            Layout.fillWidth: true
            visible: root.inForm
            busy: root.mutating
            secretReady: root.secretReady
            defaultTtl: root.defaultTtl
            ttlCeiling: root.ttlCeiling
            onSubmitRequested: (payload) => root.submitEdit(payload)
            onBackRequested: root.viewState = "list"
        }

        CredentialOutcomeView {
            Layout.fillWidth: true
            visible: root.inResult || root.inError
            failed: root.inError
            title: result.title
            text: result.text
            credentialId: result.credentialId
            secret: result.secret
            expiryText: result.expiryText
            onCloseRequested: root.close()
            onBackRequested: root.viewState = "list"
        }
    }
}
