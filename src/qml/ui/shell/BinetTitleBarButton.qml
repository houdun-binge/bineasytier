/*
 * BinetTitleBarButton — 无边框窗口标题栏控制按钮（关闭/最小化/最大化/还原）
 *
 * 仅 BinetWindow 内部使用：无文字，图标用 Canvas 绘制，
 * 悬停淡底色，关闭钮悬停变红底白叉。
 */
import QtQuick
import QtQuick.Controls
import BinEasyTier

AbstractButton {
    id: control

    property string kind: "minimize"  // minimize | maximize | restore | close

    implicitWidth: 44
    implicitHeight: 32

    readonly property bool isClose: kind === "close"

    background: Rectangle {
        radius: BinetTheme.radiusSm
        color: control.isClose && control.hovered
               ? BinetTheme.destructive
               : control.hovered ? BinetTheme.secondaryHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinetTheme.durationFast } }
    }

    contentItem: Canvas {
        width: 12
        height: 12
        anchors.centerIn: parent
        contextType: "2d"
        onPaint: {
            const ctx = getContext("2d")
            const danger = control.isClose && control.hovered
            ctx.strokeStyle = danger ? BinetTheme.destructiveForeground : BinetTheme.mutedForeground
            ctx.lineWidth = 1.2
            ctx.lineCap = "round"
            ctx.beginPath()
            if (control.kind === "minimize") {
                ctx.moveTo(2, height - 3)
                ctx.lineTo(width - 2, height - 3)
            } else if (control.kind === "maximize") {
                ctx.strokeRect(2, 2, width - 4, height - 4)
            } else if (control.kind === "restore") {
                // 双矩形：后窗 + 前窗
                ctx.strokeRect(4, 1, width - 6, height - 6)
                ctx.beginPath()
                ctx.moveTo(2, 4)
                ctx.lineTo(2, height - 3)
                ctx.lineTo(width - 5, height - 3)
            } else {
                ctx.moveTo(1.5, 1.5)
                ctx.lineTo(width - 1.5, height - 1.5)
                ctx.moveTo(width - 1.5, 1.5)
                ctx.lineTo(1.5, height - 1.5)
            }
            ctx.stroke()
        }

        // 悬停状态变化时重绘
        Connections {
            target: control
            function onHoveredChanged() { parent.requestPaint() }
        }
    }
}
