/* @brief 网络运行状态页面：通过自定义 Tab 展示当前网络的节点信息列表和运行日志，支持日志导出，Swb 控件迁移版 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import BinEasyTier
import SwbControls

// 网络运行状态页面：展示当前网络的节点信息与运行日志
/* @brief 运行状态根容器，包含节点信息 Tab、运行日志 Tab 与页面级导出日志按钮 */
ColumnLayout {
    id: root

    Layout.fillWidth: true
    Layout.fillHeight: true
    spacing: 0

    Theme { id: appTheme }

    /* 根据连接类型等级字符串返回对应颜色 */
    function statusColor(level) {
        if (level === "green") return appTheme.statusGreen
        if (level === "orange") return appTheme.statusOrange
        if (level === "red") return appTheme.statusRed
        if (level === "blue") return appTheme.statusBlue
        return SwbTheme.withAlpha(SwbTheme.foreground, 0.15)
    }

    // ==================== 实时流量曲线 ====================

    /// 曲线采样容量：约等于 3 分钟心跳历史（3 秒/采样）
    readonly property int kTrafficCapacity: 60

    /// RX/TX 速率历史采样（字节/秒），新数据 push 到尾部、超容量 shift 头部
    property var rxHistory: []
    property var txHistory: []

    /// 纵轴自适应峰值（字节/秒），取历史窗口最大值的 1.15 倍并保证 1KB/s 起量
    property double trafficPeak: 1024

    /// 当前速率显示文本（由心跳信号驱动更新）
    property string rxRateText: qsTr("0 B/s")
    property string txRateText: qsTr("0 B/s")
    /// 累计收发量显示文本
    property string rxTotalText: ""
    property string txTotalText: ""

    /* 字节数格式化为人类可读文本（B/KB/MB/GB） */
    function formatBytes(bytes) {
        const value = Math.max(0, bytes)
        const units = ["B", "KB", "MB", "GB", "TB"]
        let v = value
        let i = 0
        while (v >= 1024 && i < units.length - 1) {
            v /= 1024
            i++
        }
        if (i === 0)
            return Math.round(v) + " " + units[i]
        return (v >= 100 ? v.toFixed(0) : v.toFixed(1)) + " " + units[i]
    }

    /* 字节速率格式化（末尾带 /s） */
    function formatRate(bytesPerSec) {
        return formatBytes(bytesPerSec) + "/s"
    }

    /* 清空曲线历史（切换查看实例或实例停止时调用） */
    function clearTrafficHistory() {
        rxHistory = []
        txHistory = []
        trafficPeak = 1024
        rxRateText = qsTr("0 B/s")
        txRateText = qsTr("0 B/s")
        rxTotalText = ""
        txTotalText = ""
        trafficCanvas.requestPaint()
    }

    /* 在 Canvas 上绘制 RX/TX 双曲线：横向网格线 + 折线 + 底部渐变填充 */
    function paintTrafficChart() {
        const ctx = trafficCanvas.getContext("2d")
        const w = trafficCanvas.width
        const h = trafficCanvas.height
        ctx.clearRect(0, 0, w, h)

        // 横向网格线（4 等分）
        ctx.lineWidth = 1
        ctx.strokeStyle = SwbTheme.withAlpha(SwbTheme.border, 0.6)
        for (let g = 1; g <= 3; g++) {
            const gy = (h / 4) * g
            ctx.beginPath()
            ctx.moveTo(0, gy)
            ctx.lineTo(w, gy)
            ctx.stroke()
        }

        drawTrafficSeries(ctx, rxHistory, appTheme.statusBlue, w, h)
        drawTrafficSeries(ctx, txHistory, appTheme.statusOrange, w, h)
    }

    /* 绘制单条速率曲线：折线描边 + 底部渐变填充，数据靠右对齐 */
    function drawTrafficSeries(ctx, history, color, w, h) {
        if (!history || history.length === 0)
            return

        const n = history.length
        const xStep = w / (kTrafficCapacity - 1)
        const startX = w - (n - 1) * xStep

        ctx.beginPath()
        for (let i = 0; i < n; i++) {
            const x = startX + i * xStep
            const ratio = Math.min(1, history[i] / trafficPeak)
            const y = h - 4 - ratio * (h - 12)
            if (i === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.strokeStyle = color
        ctx.lineWidth = 1.6
        ctx.stroke()

        // 封闭到底边做渐变填充
        ctx.lineTo(startX + (n - 1) * xStep, h)
        ctx.lineTo(startX, h)
        ctx.closePath()
        const grad = ctx.createLinearGradient(0, 0, 0, h)
        grad.addColorStop(0, SwbTheme.withAlpha(color, 0.22))
        grad.addColorStop(1, SwbTheme.withAlpha(color, 0.02))
        ctx.fillStyle = grad
        ctx.fill()
    }

    // 心跳流量信号：仅当前查看实例的数据进曲线，其余实例忽略
    Connections {
        target: VpnRuntimeService
        function onInstanceTrafficChanged(instanceName, rxRate, txRate, rxTotal, txTotal) {
            if (instanceName !== VpnRuntimeService.activeInstanceName)
                return

            root.rxHistory.push(rxRate)
            root.txHistory.push(txRate)
            if (root.rxHistory.length > root.kTrafficCapacity)
                root.rxHistory.shift()
            if (root.txHistory.length > root.kTrafficCapacity)
                root.txHistory.shift()

            // 纵轴峰值自适应：历史窗口最大值的 1.15 倍，最低 1KB/s 起量
            let peak = 1024
            for (let i = 0; i < root.rxHistory.length; i++)
                peak = Math.max(peak, root.rxHistory[i])
            for (let i = 0; i < root.txHistory.length; i++)
                peak = Math.max(peak, root.txHistory[i])
            root.trafficPeak = peak * 1.15

            root.rxRateText = root.formatRate(rxRate)
            root.txRateText = root.formatRate(txRate)
            root.rxTotalText = root.formatBytes(rxTotal)
            root.txTotalText = root.formatBytes(txTotal)
            trafficCanvas.requestPaint()
        }

        // 切换查看实例或节点清空时重置曲线，避免跨实例数据混叠
        function onActiveInstanceNameChanged() {
            root.clearTrafficHistory()
        }
    }

    // 标签栏：直接使用 SwbControls 的 SwbTabBar（line 变体，按钮均分宽度）
    SwbTabBar {
        id: tabBar
        Layout.fillWidth: true
        variant: "line"

        SwbTabButton {
            text: qsTr("运行状态")
            // 绑定页面根宽而非 tabBar.width：后者经 implicitWidth 依赖子项宽度，会形成绑定循环
            width: root.width / 2
        }
        SwbTabButton {
            text: qsTr("运行日志")
            width: root.width / 2
        }
    }

    // 标签栏底部分隔线
    Rectangle {
        Layout.fillWidth: true
        height: 1
        color: SwbTheme.border
    }

    // 内容区：两个标签页按索引切换
    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: tabBar.currentIndex

        // ========== 标签页1：运行状态 ==========
        Item {

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: SwbTheme.spaceMd
                spacing: SwbTheme.spaceMd

                // 空状态：暂无节点信息
                SwbLabel {
                    visible: VpnRuntimeService.nodeInfoModel.count === 0
                    text: qsTr("暂无节点信息")
                    font.pixelSize: 24
                    color: SwbTheme.mutedForeground
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                // 实时流量面板：RX/TX 双曲线 + 当前速率与累计量
                Card {
                    visible: VpnRuntimeService.nodeInfoModel.count > 0
                    Layout.fillWidth: true
                    density: "roomy"
                    contentSpacing: SwbTheme.spaceSm

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: SwbTheme.spaceSm

                        // 标题行：图例（下行/上行）+ 当前速率
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: SwbTheme.spaceSm

                            SwbLabel {
                                text: qsTr("实时流量")
                            }

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: appTheme.statusBlue
                            }

                            SwbLabel {
                                text: qsTr("下行 %1").arg(root.rxRateText)
                                font: FontHelper.smallFont
                                color: SwbTheme.mutedForeground
                            }

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: appTheme.statusOrange
                            }

                            SwbLabel {
                                text: qsTr("上行 %1").arg(root.txRateText)
                                font: FontHelper.smallFont
                                color: SwbTheme.mutedForeground
                            }

                            Item { Layout.fillWidth: true }

                            // 累计收发量（有心跳数据后非空）
                            SwbLabel {
                                visible: root.rxTotalText !== ""
                                text: qsTr("累计 ↓%1 ↑%2").arg(root.rxTotalText).arg(root.txTotalText)
                                font: FontHelper.smallFont
                                color: SwbTheme.mutedForeground
                            }
                        }

                        // 双曲线画布：数据靠右对齐，新采样从右侧进入
                        Canvas {
                            id: trafficCanvas
                            Layout.fillWidth: true
                            Layout.preferredHeight: 104

                            onPaint: root.paintTrafficChart()
                            onWidthChanged: requestPaint()
                        }
                    }
                }

                // 节点列表标题行：数量 + 延迟排序开关
                RowLayout {
                    visible: VpnRuntimeService.nodeInfoModel.count > 0
                    Layout.fillWidth: true
                    spacing: SwbTheme.spaceSm

                    SwbLabel {
                        text: qsTr("在线节点（%1）").arg(VpnRuntimeService.nodeInfoModel.count)
                    }

                    Item { Layout.fillWidth: true }

                    SwbLabel {
                        text: qsTr("按延迟排序")
                        font: FontHelper.smallFont
                        color: SwbTheme.mutedForeground
                    }

                    SwbSwitch {
                        checked: VpnRuntimeService.nodeInfoModel.sortByLatency
                        onToggled: VpnRuntimeService.nodeInfoModel.sortByLatency = checked
                    }
                }

                // 节点信息列表
                ListView {
                    id: nodeListView
                    visible: VpnRuntimeService.nodeInfoModel.count > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: VpnRuntimeService.nodeInfoModel
                    spacing: SwbTheme.spaceMd
                    clip: true

                    ScrollBar.vertical: SwbScrollBar {}

                    // 每个节点用 Card 组件展示（紧凑档：14 内边距）
                    delegate: Card {
                        width: nodeListView.width
                        density: "tight"
                        contentSpacing: 6

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            // 第一行：虚拟IP + 主机名 + 本机标记 + 连接类型标记
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: SwbTheme.spaceSm

                                // 虚拟 IP（加粗前景色强调）
                                SwbLabel {
                                    text: virtualIp || ""
                                    font.bold: true
                                }

                                // 主机名
                                SwbLabel {
                                    text: hostname || ""
                                }

                                Item { Layout.fillWidth: true }

                                // 本机标记：柔和前景色徽章
                                Rectangle {
                                    visible: isLocalNode === true
                                    radius: 4
                                    color: SwbTheme.withAlpha(SwbTheme.foreground, 0.12)
                                    implicitWidth: localLabel.implicitWidth + 8
                                    implicitHeight: localLabel.implicitHeight + 4

                                    SwbLabel {
                                        id: localLabel
                                        anchors.centerIn: parent
                                        text: qsTr("本机")
                                        font: FontHelper.smallFont
                                    }
                                }

                                // 连接类型标记：颜色通过状态色统一管理
                                Rectangle {
                                    visible: !(isLocalNode === true)
                                    radius: 4
                                    color: statusColor(connectionTypeLevel)
                                    implicitWidth: typeLabel.implicitWidth + 8
                                    implicitHeight: typeLabel.implicitHeight + 4

                                    SwbLabel {
                                        id: typeLabel
                                        anchors.centerIn: parent
                                        text: connectionTypeText || ""
                                        font: FontHelper.smallFont
                                        color: connectionTypeTextColor === "onColor" ? appTheme.textOnColor : SwbTheme.foreground
                                    }
                                }
                            }

                            // 第二行：延迟 + 协议信息 + 收发流量
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                // 延迟显示：绿(<60ms) / 橙(<200ms) / 红(>=200ms)
                                SwbLabel {
                                    text: latencyText
                                    font: FontHelper.smallFont
                                    color: latencyLevel === "unknown" ? SwbTheme.mutedForeground : statusColor(latencyLevel)
                                    // 非本机节点或本机有延迟时显示
                                    visible: showLatency
                                }

                                // 协议信息（如 UDP/TCP）
                                SwbLabel {
                                    text: protocol || ""
                                    font: FontHelper.smallFont
                                    color: SwbTheme.mutedForeground
                                    visible: (protocol || "") !== ""
                                }

                                Item { Layout.fillWidth: true }

                                // 该节点的累计收发流量（有数据时右对齐显示）
                                SwbLabel {
                                    visible: rxBytes > 0 || txBytes > 0
                                    text: qsTr("↓%1 ↑%2")
                                        .arg(root.formatBytes(rxBytes))
                                        .arg(root.formatBytes(txBytes))
                                    font: FontHelper.smallFont
                                    color: SwbTheme.mutedForeground
                                }
                            }
                        }
                    }
                }
            }
        }

        // ========== 标签页2：运行日志 ==========
        Item {

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: SwbTheme.spaceMd
                spacing: 0

                // 空状态：暂无日志
                SwbLabel {
                    visible: VpnRuntimeService.daemonLogModel.count === 0
                    text: qsTr("暂无日志")
                    font.pixelSize: 24
                    color: SwbTheme.mutedForeground
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                // 日志文本框：使用控件内置滚动条，文本自动避开滚动区域边界
                SwbScrollView {
                    id: logScrollView
                    visible: VpnRuntimeService.daemonLogModel.count > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    SwbTextArea {
                        id: runtimeLogTextArea
                        text: VpnRuntimeService.daemonLogModel.plainText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.WrapAnywhere
                        // 日志展示用无背景纯文本形态
                        background: null

                        onTextChanged: cursorPosition = length
                    }
                }
            }
        }
    }

    // 隐藏辅助输入框：实现跨平台剪贴板复制
    TextInput {
        id: clipboardHelper
        visible: false
        width: 0
        height: 0
    }

    // 本机虚拟 IP（网络运行时非空）：依赖 count 属性变化，节点上线后自动刷新
    readonly property string localIp: VpnRuntimeService.nodeInfoModel.count > 0
                                      ? VpnRuntimeService.nodeInfoModel.localVirtualIp()
                                      : ""

    // 复制文本到系统剪贴板
    function copyToClipboard(text) {
        clipboardHelper.text = text
        clipboardHelper.selectAll()
        clipboardHelper.copy()
    }

    // 页面底部工具栏：复制虚拟 IP / 管理密钥 / 导出日志（运行状态 / 运行日志两个标签页均可见）
    RowLayout {
        Layout.fillWidth: true
        Layout.margins: SwbTheme.spaceMd
        spacing: SwbTheme.spaceSm

        // 本机虚拟 IP 快捷复制：运行时显示 IP 文本，点击复制到剪贴板（按钮文字短暂反馈）
        SwbButton {
            id: copyIpButton

            visible: root.localIp !== ""
            variant: "outline"
            text: copyFeedbackTimer.running ? qsTr("已复制 ✓")
                                            : qsTr("复制虚拟IP：%1").arg(root.localIp)
            onClicked: {
                root.copyToClipboard(root.localIp)
                copyFeedbackTimer.restart()
            }

            Timer {
                id: copyFeedbackTimer
                interval: 1500
            }
        }

        Item { Layout.fillWidth: true }

        SwbButton {
            variant: "outline"
            text: qsTr("管理临时节点密钥")
            enabled: NetworkPageViewModel.currentInstanceSecureMode
            onClicked: {
                // 懒加载：active 同步创建实例后立即 open（onLoaded 时机 Dialog 尚未 attach Overlay，open 不生效）
                manageCredentialDialogLoader.active = true
                manageCredentialDialogLoader.item.open()
            }
        }

        SwbButton {
            text: qsTr("导出日志")
            onClicked: exportLogDialog.open()
        }
    }

    // 管理临时节点密钥对话框（懒加载：用到时创建，关闭即卸载释放资源）
    Component {
        id: manageCredentialDialogComponent
        CredentialManageDialog {
            onClosed: manageCredentialDialogLoader.active = false
        }
    }

    Loader {
        id: manageCredentialDialogLoader
        active: false
        sourceComponent: manageCredentialDialogComponent
    }

    // 导出日志文件对话框
    FileDialog {
        id: exportLogDialog
        title: qsTr("导出日志")
        nameFilters: [qsTr("日志文件 (*.log)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.SaveFile
        currentFile: AppState.homeDirectory + "/bineasytier.log"
        onAccepted: {
            VpnRuntimeService.exportLog(selectedFile.toString())
        }
    }
}
