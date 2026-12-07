/*
 * 实时流量面板
 *
 * 标题 + 图例（下行/上行当前速率）+ 累计量 + 双曲线画布。
 * 采样来自 VpnRuntimeService.instanceTrafficChanged，只收当前查看实例的数据：
 * 切换查看实例或停止时清空历史，否则两个配置的曲线会接在一起。
 *
 * 纵轴自适应：取历史窗口最大值的 1.15 倍，并保证 1KB/s 起量
 * （全零时也有可视刻度，不会把曲线压在底边）。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    /// 采样容量：约 3 分钟心跳历史（3 秒/采样）
    readonly property int capacity: 60

    /// RX/TX 速率历史（字节/秒）：新采样追加到尾部，超容量从头丢
    property var rxHistory: []
    property var txHistory: []

    /// 纵轴峰值（字节/秒）
    property double peak: 1024

    /// 当前速率文本
    property string rxRateText: qsTr("0 B/s")
    property string txRateText: qsTr("0 B/s")
    /// 累计收发文本（有心跳数据前为空）
    property string rxTotalText: ""
    property string txTotalText: ""

    radius: BinEasytierTheme.radiusSm
    color: BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.028)
    implicitHeight: column.implicitHeight + 28

    Theme { id: theme }

    /// 清空采样与显示值（切换查看实例、实例停止时调用）
    function clear() {
        rxHistory = []
        txHistory = []
        peak = 1024
        rxRateText = qsTr("0 B/s")
        txRateText = qsTr("0 B/s")
        rxTotalText = ""
        txTotalText = ""
        canvas.requestPaint()
    }

    /// 追加一次心跳采样并刷新显示
    function appendSample(rxRate, txRate, rxTotal, txTotal) {
        // 直接 push 进 var 属性不会触发变更通知，画布靠 requestPaint 手动重绘
        rxHistory.push(rxRate)
        txHistory.push(txRate)
        while (rxHistory.length > capacity)
            rxHistory.shift()
        while (txHistory.length > capacity)
            txHistory.shift()

        let nextPeak = 1024
        for (let i = 0; i < rxHistory.length; i++)
            nextPeak = Math.max(nextPeak, rxHistory[i])
        for (let i = 0; i < txHistory.length; i++)
            nextPeak = Math.max(nextPeak, txHistory[i])
        peak = nextPeak * 1.15

        rxRateText = BinEasytierFormat.rate(rxRate)
        txRateText = BinEasytierFormat.rate(txRate)
        rxTotalText = BinEasytierFormat.bytes(rxTotal)
        txTotalText = BinEasytierFormat.bytes(txTotal)
        canvas.requestPaint()
    }

    /// 重绘：横向网格线 + 双曲线
    function paint() {
        const ctx = canvas.getContext("2d")
        const w = canvas.width
        const h = canvas.height
        ctx.clearRect(0, 0, w, h)

        ctx.lineWidth = 1
        ctx.strokeStyle = BinEasytierTheme.withAlpha(BinEasytierTheme.border, 0.6)
        for (let g = 1; g <= 3; g++) {
            const gy = (h / 4) * g
            ctx.beginPath()
            ctx.moveTo(0, gy)
            ctx.lineTo(w, gy)
            ctx.stroke()
        }

        paintSeries(ctx, rxHistory, theme.statusBlue, w, h)
        paintSeries(ctx, txHistory, theme.statusOrange, w, h)
    }

    /// 单条曲线：折线描边 + 底部渐变填充，数据靠右对齐
    function paintSeries(ctx, history, color, w, h) {
        if (!history || history.length === 0)
            return

        const n = history.length
        const xStep = w / (capacity - 1)
        const startX = w - (n - 1) * xStep

        ctx.beginPath()
        for (let i = 0; i < n; i++) {
            const x = startX + i * xStep
            const y = h - 4 - Math.min(1, history[i] / peak) * (h - 12)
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
        grad.addColorStop(0, BinEasytierTheme.withAlpha(color, 0.22))
        grad.addColorStop(1, BinEasytierTheme.withAlpha(color, 0.02))
        ctx.fillStyle = grad
        ctx.fill()
    }

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: 14
        spacing: BinEasytierTheme.spaceSm

        // 标题行：图例 + 当前速率 + 累计量
        RowLayout {
            Layout.fillWidth: true
            spacing: BinEasytierTheme.spaceSm

            BinEasytierLabel {
                text: qsTr("实时流量")
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: BinEasytierTheme.foreground
            }

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: theme.statusBlue
            }

            BinEasytierLabel {
                text: qsTr("下行 %1").arg(root.rxRateText)
                font.pixelSize: 11
                color: BinEasytierTheme.mutedForeground
            }

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: theme.statusOrange
            }

            BinEasytierLabel {
                text: qsTr("上行 %1").arg(root.txRateText)
                font.pixelSize: 11
                color: BinEasytierTheme.mutedForeground
            }

            Item { Layout.fillWidth: true }

            BinEasytierLabel {
                visible: root.rxTotalText !== ""
                text: qsTr("累计 ↓%1 ↑%2").arg(root.rxTotalText).arg(root.txTotalText)
                font.pixelSize: 11
                color: BinEasytierTheme.mutedForeground
            }
        }

        // 双曲线画布：新采样从右侧进入
        Canvas {
            id: canvas

            Layout.fillWidth: true
            Layout.preferredHeight: 104

            onPaint: root.paint()
            onWidthChanged: requestPaint()
        }
    }

    Connections {
        target: VpnRuntimeService

        function onInstanceTrafficChanged(instanceName, rxRate, txRate, rxTotal, txTotal) {
            // 只收当前查看实例的采样
            if (instanceName !== VpnRuntimeService.activeInstanceName)
                return
            root.appendSample(rxRate, txRate, rxTotal, txTotal)
        }

        function onActiveInstanceNameChanged() {
            root.clear()
        }
    }
}
