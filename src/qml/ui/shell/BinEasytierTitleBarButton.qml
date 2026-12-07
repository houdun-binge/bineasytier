/*
 * BinEasytierTitleBarButton — 无边框窗口标题栏控制按钮（关闭/最小化/最大化/还原）
 *
 * 仅 BinEasytierWindow 内部使用：无文字，图标用 Canvas 绘制，
 * 悬停淡底色，关闭钮悬停变红底白叉。
 *
 * 注意：Control 会接管 contentItem 的几何（撑满内容区），因此 Canvas
 * 铺满整个按钮，在 onPaint 里手动居中到固定 12×12 图标框——
 * 否则图标会随按钮尺寸被拉伸（历史上叉号曾撑满 44×32 的整个按钮）。
 */
import QtQuick
import QtQuick.Controls
import BinEasyTier

AbstractButton {
    id: control

    property string kind: "minimize"  // minimize | maximize | restore | close

    implicitWidth: 38
    implicitHeight: 28

    readonly property bool isClose: kind === "close"

    background: Rectangle {
        radius: BinEasytierTheme.radiusSm
        color: control.isClose && control.hovered
               ? BinEasytierTheme.destructive
               : control.hovered ? BinEasytierTheme.secondaryHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }

    contentItem: Canvas {
        anchors.fill: parent
        contextType: "2d"

        // 固定图标框：无论按钮多大，图形始终是居中的 12×12
        readonly property real glyphSize: 12

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            // 居中 12×12 图标框
            ctx.translate((width - glyphSize) / 2, (height - glyphSize) / 2)
            const w = glyphSize
            const h = glyphSize
            const danger = control.isClose && control.hovered
            ctx.strokeStyle = danger ? BinEasytierTheme.destructiveForeground : BinEasytierTheme.mutedForeground
            ctx.lineWidth = 1.2
            ctx.lineCap = "round"
            ctx.beginPath()
            if (control.kind === "minimize") {
                ctx.moveTo(2, h - 3)
                ctx.lineTo(w - 2, h - 3)
            } else if (control.kind === "maximize") {
                ctx.strokeRect(2, 2, w - 4, h - 4)
            } else if (control.kind === "restore") {
                // 双矩形：后窗 + 前窗
                ctx.strokeRect(4, 1, w - 6, h - 6)
                ctx.beginPath()
                ctx.moveTo(2, 4)
                ctx.lineTo(2, h - 3)
                ctx.lineTo(w - 5, h - 3)
            } else {
                ctx.moveTo(1.5, 1.5)
                ctx.lineTo(w - 1.5, h - 1.5)
                ctx.moveTo(w - 1.5, 1.5)
                ctx.lineTo(1.5, h - 1.5)
            }
            ctx.stroke()
        }

        // 悬停状态或最大化/还原切换时重绘
        Connections {
            target: control
            function onHoveredChanged() { parent.requestPaint() }
            function onKindChanged() { parent.requestPaint() }
        }
        Component.onCompleted: requestPaint()
    }
}
