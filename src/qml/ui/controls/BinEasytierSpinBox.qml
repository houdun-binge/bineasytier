/*
 * BinEasytierSpinBox v2 — 数值输入
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

SpinBox {
    id: control

    implicitWidth: 140
    implicitHeight: BinEasytierTheme.controlHeight

    font.pixelSize: BinEasytierTheme.fontSize

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinEasytierTheme.focusRing
                    : control.hovered ? BinEasytierTheme.strongBorder
                    : BinEasytierTheme.border

        Behavior on border.color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        width: 28
        height: parent.height
        radius: BinEasytierTheme.radius
        color: control.up.pressed ? BinEasytierTheme.secondaryHover
             : control.up.hovered ? BinEasytierTheme.surfaceHover : "transparent"

        // 上箭头
        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinEasytierTheme.mutedForeground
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
        radius: BinEasytierTheme.radius
        color: control.down.pressed ? BinEasytierTheme.secondaryHover
             : control.down.hovered ? BinEasytierTheme.surfaceHover : "transparent"

        Canvas {
            anchors.centerIn: parent
            width: 10; height: 6
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinEasytierTheme.mutedForeground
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
