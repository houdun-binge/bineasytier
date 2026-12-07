/*
 * 凭证列表视图
 *
 * 四种状态互斥：加载中 / 空 / 有数据 / 无实例。判定集中在本组件内，
 * 调用方只传 listing、busy 与模型，不必在外层重复写 count === 0 之类的条件。
 *
 * 对外只有意图信号，不直接调服务 —— 这样列表视图可以脱离 ViewModel 单独渲染。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    /// 凭证列表模型（CredentialListModel）
    required property var listModel
    /// 目标实例名；为空时不显示引导文案
    property string instanceName: ""
    /// 正在拉取列表
    property bool listing: false
    /// 正在提交变更（签发 / 更新 / 撤销）
    property bool busy: false

    /// 列表可视高度
    property int listHeight: 260

    signal editRequested(var data)
    signal revokeRequested(string credentialId)
    signal createRequested()
    signal refreshRequested()
    signal closeRequested()

    readonly property int count: root.listModel ? root.listModel.count : 0
    readonly property bool idle: !root.listing && !root.busy
    readonly property bool hasRows: root.count > 0

    spacing: BinEasytierTheme.spaceSm

    BinEasytierLabel {
        Layout.fillWidth: true
        visible: root.instanceName !== ""
        text: qsTr("当前实例「%1」已签发的临时凭证。").arg(root.instanceName)
        font: FontHelper.smallFont
        color: BinEasytierTheme.mutedForeground
        wrapMode: Text.WordWrap
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        visible: root.listing
        text: qsTr("加载中…")
        font: FontHelper.smallFont
        color: BinEasytierTheme.mutedForeground
    }

    // 空态：用统一占位而不是一条居中的大字标签
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: root.listHeight
        visible: !root.listing && !root.hasRows

        BinEasytierEmptyState {
            anchors.centerIn: parent
            width: Math.min(parent.width, 360)
            icon: "qrc:/icons/test.svg"
            title: qsTr("暂无已签发的临时凭证")
            hint: qsTr("签发后把密钥分发给其他节点，即可让它们临时加入当前网络。")
        }
    }

    BinEasytierScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: root.listHeight
        visible: !root.listing && root.hasRows
        clip: true

        ListView {
            id: credentialListView

            model: root.listModel
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds

            delegate: CredentialRow {
                busy: root.busy
                onEditRequested: (data) => root.editRequested(data)
                onRevokeRequested: (credentialId) => root.revokeRequested(credentialId)
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: BinEasytierTheme.spaceSm

        Item { Layout.fillWidth: true }

        BinEasytierButton {
            text: qsTr("新增临时节点密钥")
            enabled: root.idle
            onClicked: root.createRequested()
        }
        BinEasytierButton {
            variant: "outline"
            text: qsTr("刷新")
            enabled: root.idle
            onClicked: root.refreshRequested()
        }
        BinEasytierButton {
            variant: "outline"
            text: qsTr("关闭")
            enabled: !root.busy
            onClicked: root.closeRequested()
        }
    }
}
