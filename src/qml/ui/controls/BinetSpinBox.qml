/*
 * BinetSpinBox v2 — 数值输入
 */
import QtQuick
import QtQuick.Controls
import BinEasyTier

SpinBox {
    id: control

    implicitWidth: 140
    implicitHeight: BinetTheme.controlHeight

    font.pixelSize: BinetTheme.fontSize
    renderType: Text.QtRendering
    color: BinetTheme.foreground
    selectionColor: BinetTheme.ring
    selectedTextColor: BinetTheme.foreground
    placeholderTextColor: BinetTheme.faintForeground

    background: Rectangle {
        radius: BinetTheme.radius
        color: BinetTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinetTheme.focusRing
                    : control.hovered ? BinetTheme.strongBorder
                    : BinetTheme.border

        Behavior on border.color { ColorAnimation { duration: BinetTheme.durationFast } }
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        width: 28
        height: parent.height
        radius: BinetTheme.radius
        color: control.up.pressed ? BinetTheme.secondaryHover
             : control.up.hovered ? BinetTheme.surfaceHover : "transparent"

        // 上箭头
        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinetTheme.mutedForeground
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(0.5, height - 0.5)
                ctx.lineTo(width / 2, 0.5)
                ctx.lineTo(width - 0.5, height - 0.5)
                ctx.stroke()
            }
        }
    }

    down.indicator: Rectangle {
        x: control.mirrored ? parent.width - width : 0
        width: 28
        height: parent.height
        radius: BinetTheme.radius
        color: control.down.pressed ? BinetTheme.secondaryHover
             : control.down.hovered ? BinetTheme.surfaceHover : "transparent"

        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinetTheme.mutedForeground
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(0.5, 0.5)
                ctx.lineTo(width / 2, height - 0.5)
                ctx.lineTo(width - 0.5, 0.5)
                ctx.stroke()
            }
        }
    }
}
