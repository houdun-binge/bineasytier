/*
 * 实例列表
 *
 * 左侧面板：面包屑返回、标题、空态引导、配置列表、底部新建/导入。
 * 每行的渲染（状态点、副行信息、悬浮操作、启停按钮）在 components/InstanceCard.qml，
 * 本页只负责「点了之后做什么」——重命名与删除需要对话框，因此对话框留在这里。
 *
 * Swb 控件迁移页：选中项以 accent 底色块表达（无边框），运行状态以状态色指示条表达。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

Rectangle {
    id: root

    color: SwbTheme.background
    implicitWidth: 200
    implicitHeight: 400

    /* 选中指定配置实例，触发右侧面板加载 */
    signal configSelected(string instanceName)
    /* 请求新建一个配置实例 */
    signal createRequested()
    /* 请求删除指定配置实例 */
    signal deleteRequested(string instanceName)
    /* 请求重命名指定配置实例 */
    signal renameRequested(string instanceName, string newDisplayName)
    /* 请求启动指定配置实例 */
    signal startRequested(string instanceName)
    /* 请求停止指定配置实例 */
    signal stopRequested(string instanceName)
    /* 请求打开导入配置文件对话框 */
    signal importRequested()
    /* 请求返回总览页（面包屑返回） */
    signal backRequested()

    /* 待删除的实例名，弹窗确认后执行删除 */
    property string pendingDeleteInstance: ""
    /* 待重命名的实例名，弹窗确认后执行重命名 */
    property string pendingRenameInstance: ""
    /* 刚完成复制操作的实例名，用于卡片 IP 文本的短暂反馈 */
    property string copiedInstance: ""

    /* 隐藏的剪贴板写入器：卡片上的虚拟 IP 点击复制走它 */
    BinetClipboard { id: clipboard }

    /* 复制反馈定时器：1.5s 后恢复 IP 文本显示 */
    Timer {
        id: copyFeedbackTimer
        interval: 1500
        onTriggered: root.copiedInstance = ""
    }

    /* 复制实例虚拟 IP 到剪贴板并给出短暂反馈 */
    function copyInstanceIp(instanceName, ip) {
        clipboard.copy(ip)
        root.copiedInstance = instanceName
        copyFeedbackTimer.restart()
    }

    /* 弹出删除确认对话框，绑定待删除实例名 */
    function requestDelete(instanceName, labelText) {
        root.pendingDeleteInstance = instanceName
        deleteDialog.messageText = qsTr("确定要删除配置「%1」吗？此操作不可撤销。").arg(labelText)
        deleteDialog.open()
    }

    /* 弹出重命名对话框，预填当前名称 */
    function requestRename(instanceName, labelText) {
        root.pendingRenameInstance = instanceName
        renameField.text = labelText
        renameDialog.open()
    }

    // ============================================
    // 删除确认对话框
    // ============================================
    BinetDialog {
        id: deleteDialog

        title: qsTr("删除配置")
        preferredWidth: 360
        standardButtons: Dialog.Yes | Dialog.No

        property string messageText: ""

        SwbLabel {
            text: deleteDialog.messageText
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 320
        }

        onAccepted: {
            if (root.pendingDeleteInstance !== "") {
                root.deleteRequested(root.pendingDeleteInstance)
                root.pendingDeleteInstance = ""
            }
        }
        onRejected: root.pendingDeleteInstance = ""
    }

    // ============================================
    // 重命名对话框
    // ============================================
    BinetDialog {
        id: renameDialog

        title: qsTr("重命名配置")
        preferredWidth: 420
        standardButtons: Dialog.Ok | Dialog.Cancel

        SwbTextField {
            id: renameField

            width: parent.width
            placeholderText: qsTr("请输入新的配置名称")
        }

        onOpened: {
            renameField.forceActiveFocus()
            renameField.selectAll()
        }
        onAccepted: {
            const newName = renameField.text.trim()
            if (newName === "" || root.pendingRenameInstance === "") {
                root.pendingRenameInstance = ""
                return
            }
            root.renameRequested(root.pendingRenameInstance, newName)
            root.pendingRenameInstance = ""
        }
        onRejected: root.pendingRenameInstance = ""
    }

    // ============================================
    // 主体布局
    // ============================================
    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: SwbTheme.spaceLg
        anchors.leftMargin: SwbTheme.spaceSm
        anchors.rightMargin: SwbTheme.spaceSm
        anchors.bottomMargin: SwbTheme.spaceMd
        spacing: SwbTheme.spaceMd

        // 面包屑式返回：点击回到总览卡片页
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: -SwbTheme.spaceXs
            spacing: SwbTheme.spaceXs

            Rectangle {
                id: backButton

                Layout.preferredWidth: backRow.implicitWidth + 12
                Layout.preferredHeight: 22
                radius: 6
                color: backHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.06)
                                         : "transparent"

                Behavior on color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
                }

                HoverHandler {
                    id: backHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    onTapped: root.backRequested()
                }

                Row {
                    id: backRow

                    anchors.centerIn: parent
                    spacing: 3

                    SwbLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "‹"
                        font.pixelSize: 14
                        color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
                    }

                    SwbLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("总览")
                        font.pixelSize: 12
                        color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        SwbLabel {
            text: qsTr("实例列表")
            font.pixelSize: 20
            font.bold: true
            color: SwbTheme.foreground
        }

        // 空态引导：浅灰底 + 虚线边框 + 说明 + 新建主操作
        Rectangle {
            visible: configListView.count === 0
            Layout.fillWidth: true
            height: emptyGuideColumn.implicitHeight + 40
            radius: SwbTheme.radiusSm
            color: SwbTheme.withAlpha(SwbTheme.mutedForeground, 0.05)

            Canvas {
                id: emptyGuideBorder

                anchors.fill: parent

                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.strokeStyle = SwbTheme.border
                    ctx.lineWidth = 1
                    ctx.setLineDash([4, 3])

                    const r = SwbTheme.radiusSm
                    const w = width - 1
                    const h = height - 1
                    ctx.beginPath()
                    ctx.moveTo(r, 0.5)
                    ctx.lineTo(w - r, 0.5)
                    ctx.quadraticCurveTo(w, 0.5, w, r + 0.5)
                    ctx.lineTo(w, h - r)
                    ctx.quadraticCurveTo(w, h, w - r, h)
                    ctx.lineTo(r, h)
                    ctx.quadraticCurveTo(0.5, h, 0.5, h - r)
                    ctx.lineTo(0.5, r + 0.5)
                    ctx.quadraticCurveTo(0.5, 0.5, r, 0.5)
                    ctx.stroke()
                }
            }

            ColumnLayout {
                id: emptyGuideColumn

                anchors.fill: parent
                anchors.margins: SwbTheme.spaceLg
                spacing: SwbTheme.spaceMd

                SwbLabel {
                    text: qsTr("还没有网络配置")
                    font.bold: true
                    color: SwbTheme.foreground
                    Layout.alignment: Qt.AlignHCenter
                }

                SwbLabel {
                    text: qsTr("新建配置或从文件 / URL 导入，\n即可开始组网")
                    font: FontHelper.smallFont
                    color: SwbTheme.mutedForeground
                    horizontalAlignment: Text.AlignHCenter
                    Layout.alignment: Qt.AlignHCenter
                }

                SwbButton {
                    text: qsTr("新建配置")
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    onClicked: root.createRequested()
                }
            }
        }

        ListView {
            id: configListView

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: ConfigListModel

            ScrollBar.vertical: SwbScrollBar {}

            // 行渲染在 InstanceCard 里；这里只把行内动作接到本页的信号与对话框上
            delegate: InstanceCard {
                isSelected: NetworkPageViewModel.currentInstanceName === instanceName
                ipCopied: root.copiedInstance === instanceName

                onActivated: root.configSelected(instanceName)
                onPowerToggled: {
                    // 先选中再启停：右侧面板要跟着切到这一项
                    root.configSelected(instanceName)
                    if (running)
                        root.stopRequested(instanceName)
                    else
                        root.startRequested(instanceName)
                }
                onRenameClicked: root.requestRename(instanceName, displayName || instanceName)
                onDeleteClicked: root.requestDelete(instanceName, displayName || instanceName)
                onIpClicked: root.copyInstanceIp(instanceName, virtualIp)
            }
        }

        // 底部操作区：小号按钮，避免英文译名在窄面板上被裁切
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            SwbButton {
                Layout.fillWidth: true
                size: "sm"
                text: qsTr("新建配置")
                onClicked: root.createRequested()
            }

            SwbButton {
                Layout.fillWidth: true
                size: "sm"
                text: qsTr("导入配置")
                variant: "outline"
                onClicked: root.importRequested()
            }
        }
    }
}
