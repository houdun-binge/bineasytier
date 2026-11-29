/* @brief 网络运行状态页面：通过自定义 Tab 展示当前网络的节点信息列表和运行日志，支持日志导出，Swb 控件迁移版 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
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

    // ==================== 标签栏 ====================
    // 与配置编辑页保持同一套边距：顶部 8、左右 16，指示条只覆盖文字宽度
    SwbTabBar {
        id: tabBar
        Layout.fillWidth: true
        Layout.topMargin: SwbTheme.spaceSm
        Layout.leftMargin: SwbTheme.spaceLg
        Layout.rightMargin: SwbTheme.spaceLg
        variant: "line"

        SwbTabButton {
            text: qsTr("运行状态")
            // 绑定页面根宽而非 tabBar.width：后者经 implicitWidth 依赖子项宽度，会形成绑定循环
            width: (root.width - SwbTheme.spaceLg * 2) / 2
        }
        SwbTabButton {
            text: qsTr("运行日志")
            width: (root.width - SwbTheme.spaceLg * 2) / 2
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
                anchors.margins: SwbTheme.spaceLg
                spacing: SwbTheme.spaceMd

                // 空状态：图标 + 说明，替代单行灰字
                ColumnLayout {
                    visible: VpnRuntimeService.nodeInfoModel.count === 0
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 360)
                    spacing: SwbTheme.spaceSm

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 52
                        height: 52
                        radius: 16
                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.10)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/network-running.svg"
                            color: SwbTheme.primary
                            sourceSize.width: 22
                            sourceSize.height: 22
                            width: 22
                            height: 22
                            fillMode: Image.PreserveAspectFit
                        }
                    }

                    Item { Layout.preferredHeight: 2 }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("暂无节点信息")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                        horizontalAlignment: Text.AlignHCenter
                    }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("网络启动并与其他节点建立连接后，这里会显示在线节点、延迟与实时流量。")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                }

                // 实时流量面板：内嵌浅表面（详情页本身已是白色卡片，不再套第二层描边卡）
                Rectangle {
                    visible: VpnRuntimeService.nodeInfoModel.count > 0
                    Layout.fillWidth: true
                    radius: SwbTheme.radiusSm
                    color: SwbTheme.withAlpha(SwbTheme.foreground, 0.028)
                    implicitHeight: trafficColumn.implicitHeight + 28

                    ColumnLayout {
                        id: trafficColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: SwbTheme.spaceSm

                        // 标题行：图例（下行/上行）+ 当前速率 + 累计量
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: SwbTheme.spaceSm

                            SwbLabel {
                                text: qsTr("实时流量")
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: SwbTheme.foreground
                            }

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: appTheme.statusBlue
                            }

                            SwbLabel {
                                text: qsTr("下行 %1").arg(root.rxRateText)
                                font.pixelSize: 11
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
                                font.pixelSize: 11
                                color: SwbTheme.mutedForeground
                            }

                            Item { Layout.fillWidth: true }

                            // 累计收发量（有心跳数据后非空）
                            SwbLabel {
                                visible: root.rxTotalText !== ""
                                text: qsTr("累计 ↓%1 ↑%2").arg(root.rxTotalText).arg(root.txTotalText)
                                font.pixelSize: 11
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
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: SwbTheme.foreground
                    }

                    Item { Layout.fillWidth: true }

                    SwbLabel {
                        text: qsTr("按延迟排序")
                        font.pixelSize: 11
                        color: SwbTheme.mutedForeground
                    }

                    SwbSwitch {
                        checked: VpnRuntimeService.nodeInfoModel.sortByLatency
                        onToggled: VpnRuntimeService.nodeInfoModel.sortByLatency = checked
                    }
                }

                // 节点列表：紧凑两行行 —— IP/主机名 + 延迟；协议 + 累计收发
                ListView {
                    id: nodeListView
                    visible: VpnRuntimeService.nodeInfoModel.count > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: VpnRuntimeService.nodeInfoModel
                    spacing: SwbTheme.spaceXs
                    clip: true

                    ScrollBar.vertical: SwbScrollBar {}

                    // 两行信息行：上行「色点 + 虚拟IP + 主机名 + 类型 + 延迟」，下行「协议 + 累计收发」。
                    // 行高固定、上行始终顶对齐，字段缺失时不改变行高，保证整列节奏一致
                    delegate: Rectangle {
                        id: nodeRow

                        required property string virtualIp
                        required property string hostname
                        required property bool isLocalNode
                        required property string connectionTypeText
                        required property string connectionTypeLevel
                        required property string latencyText
                        required property string latencyLevel
                        required property bool showLatency
                        required property string protocol
                        required property real rxBytes
                        required property real txBytes

                        readonly property bool hasTraffic: rxBytes > 0 || txBytes > 0
                        readonly property color typeColor: root.statusColor(connectionTypeLevel)

                        width: nodeListView.width
                        height: 56
                        radius: SwbTheme.radiusSm
                        color: rowHover.hovered
                               ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                               : SwbTheme.withAlpha(SwbTheme.foreground, 0.022)

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        HoverHandler {
                            id: rowHover
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            anchors.topMargin: 9
                            anchors.bottomMargin: 9
                            spacing: SwbTheme.spaceSm

                            // 连接类型色点：直连绿 / 中转橙 / 服务器蓝 / 本机弱前景
                            Rectangle {
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 5
                                width: 7
                                height: 7
                                radius: 4
                                color: nodeRow.isLocalNode
                                       ? SwbTheme.withAlpha(SwbTheme.foreground, 0.35)
                                       : nodeRow.typeColor
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                                spacing: 1

                                // 第一行：虚拟 IP + 主机名 + 类型标记 + 延迟
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    // 虚拟 IP：等宽字体定宽，各行列对齐
                                    SwbLabel {
                                        Layout.alignment: Qt.AlignVCenter
                                        Layout.preferredWidth: 96
                                        text: nodeRow.virtualIp
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        font.family: "monospace"
                                        color: SwbTheme.foreground
                                        elide: Text.ElideRight
                                    }

                                    // 主机名：占据剩余宽度
                                    SwbLabel {
                                        Layout.fillWidth: true
                                        Layout.alignment: Qt.AlignVCenter
                                        text: nodeRow.hostname
                                        font.pixelSize: 12
                                        color: SwbTheme.mutedForeground
                                        elide: Text.ElideRight
                                    }

                                    // 类型标记：本机用弱前景，其他用连接类型色淡底
                                    Rectangle {
                                        Layout.alignment: Qt.AlignVCenter
                                        height: 16
                                        width: typeLabel.implicitWidth + 12
                                        radius: 4
                                        color: nodeRow.isLocalNode
                                               ? SwbTheme.withAlpha(SwbTheme.foreground, 0.10)
                                               : SwbTheme.withAlpha(nodeRow.typeColor, 0.16)

                                        SwbLabel {
                                            id: typeLabel
                                            anchors.centerIn: parent
                                            text: nodeRow.isLocalNode ? qsTr("本机") : nodeRow.connectionTypeText
                                            font.pixelSize: 10
                                            color: nodeRow.isLocalNode
                                                   ? SwbTheme.mutedForeground
                                                   : nodeRow.typeColor
                                        }
                                    }

                                    // 延迟：绿(<60ms) / 橙(<200ms) / 红(>=200ms)
                                    SwbLabel {
                                        Layout.alignment: Qt.AlignVCenter
                                        Layout.preferredWidth: 54
                                        visible: nodeRow.showLatency
                                        text: nodeRow.latencyText
                                        font.pixelSize: 11
                                        color: nodeRow.latencyLevel === "unknown"
                                               ? SwbTheme.mutedForeground
                                               : root.statusColor(nodeRow.latencyLevel)
                                        horizontalAlignment: Text.AlignRight
                                    }
                                }

                                // 第二行：传输协议 + 该节点累计收发流量
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    SwbLabel {
                                        visible: nodeRow.protocol !== ""
                                        text: nodeRow.protocol
                                        font.pixelSize: 10
                                        color: SwbTheme.mutedForeground
                                    }

                                    Item { Layout.fillWidth: true }

                                    SwbLabel {
                                        visible: nodeRow.hasTraffic
                                        text: qsTr("↓%1 ↑%2")
                                              .arg(root.formatBytes(nodeRow.rxBytes))
                                              .arg(root.formatBytes(nodeRow.txBytes))
                                        font.pixelSize: 11
                                        color: SwbTheme.mutedForeground
                                    }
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
                anchors.margins: SwbTheme.spaceLg
                spacing: SwbTheme.spaceMd

                // 空状态：图标 + 说明
                ColumnLayout {
                    visible: VpnRuntimeService.daemonLogModel.count === 0
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 360)
                    spacing: SwbTheme.spaceSm

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 52
                        height: 52
                        radius: 16
                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.10)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/log.svg"
                            color: SwbTheme.primary
                            sourceSize.width: 22
                            sourceSize.height: 22
                            width: 22
                            height: 22
                            fillMode: Image.PreserveAspectFit
                        }
                    }

                    Item { Layout.preferredHeight: 2 }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("暂无日志")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                        horizontalAlignment: Text.AlignHCenter
                    }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("网络运行后，daemon 输出的日志会实时滚动显示在这里。")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                }

                // 日志面板：与流量面板同款内嵌浅表面，文本避开滚动条边界
                Rectangle {
                    visible: VpnRuntimeService.daemonLogModel.count > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: SwbTheme.radiusSm
                    color: SwbTheme.withAlpha(SwbTheme.foreground, 0.028)
                    clip: true

                    SwbScrollView {
                        id: logScrollView
                        anchors.fill: parent
                        anchors.margins: 12
                        clip: true

                        SwbTextArea {
                            id: runtimeLogTextArea
                            text: VpnRuntimeService.daemonLogModel.plainText
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAnywhere
                            font.pixelSize: 12
                            // 日志展示用无背景纯文本形态
                            background: null

                            onTextChanged: cursorPosition = length
                        }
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

    // ==================== 底部工具栏 ====================
    // 与内容区同样的左右边距，上方加一条内嵌分隔线，两个标签页均可见
    Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: SwbTheme.spaceLg
        Layout.rightMargin: SwbTheme.spaceLg
        height: 1
        color: SwbTheme.withAlpha(SwbTheme.border, 0.8)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: SwbTheme.spaceLg
        Layout.rightMargin: SwbTheme.spaceLg
        Layout.topMargin: SwbTheme.spaceMd
        Layout.bottomMargin: SwbTheme.spaceMd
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
