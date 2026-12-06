/*
 * BinSpinBox v2 — 数值输入
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

SpinBox {
    id: control

    implicitWidth: 140
    implicitHeight: BinTheme.controlHeight

    font.pixelSize: BinTheme.fontSize

    background: Rectangle {
        radius: BinTheme.radius
        color: BinTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinTheme.focusRing
                    : control.hovered ? BinTheme.strongBorder
                    : BinTheme.border

        Behavior on border.color { ColorAnimation { duration: BinTheme.durationFast } }
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        width: 28
        height: parent.height
        radius: BinTheme.radius
        color: control.up.pressed ? BinTheme.secondaryHover
             : control.up.hovered ? BinTheme.surfaceHover : "transparent"

        // 上箭头
        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinTheme.mutedForeground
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
        radius: BinTheme.radius
        color: control.down.pressed ? BinTheme.secondaryHover
             : control.down.hovered ? BinTheme.surfaceHover : "transparent"

        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinTheme.mutedForeground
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
