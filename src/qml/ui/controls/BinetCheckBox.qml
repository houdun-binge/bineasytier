/*
 * BinetCheckBox v2 — 复选框
 *
 * 勾选动画：主色填充 + 白色对勾缩放浮现。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

CheckBox {
    id: control

    implicitHeight: BinetTheme.controlHeightSm + 4
    spacing: BinetTheme.spaceSm
    font.pixelSize: BinetTheme.fontSize

    indicator: Rectangle {
        implicitWidth: 18
        implicitHeight: 18
        x: control.leftPadding
        y: control.height / 2 - height / 2
        radius: BinetTheme.radiusSm - 2
        color: control.checked ? (control.hovered ? BinetTheme.primaryHover : BinetTheme.primary) : BinetTheme.surface
        border.width: control.checked ? 0 : control.hovered ? 1.5 : 1
        border.color: control.checked ? "transparent"
                    : control.hovered ? BinetTheme.strongBorder
                    : BinetTheme.border

        Behavior on color { ColorAnimation { duration: BinetTheme.durationFast } }
        Behavior on border.color { ColorAnimation { duration: BinetTheme.durationFast } }

        // 对勾
        Canvas {
            anchors.centerIn: parent
            width: 10
            height: 8
            visible: control.checked
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinetTheme.primaryForeground
                ctx.lineWidth = 2
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(0.5, height / 2)
                ctx.lineTo(width * 0.35, height - 1)
                ctx.lineTo(width - 0.5, 0.5)
                ctx.stroke()
            }
            scale: control.checked ? 1 : 0
            Behavior on scale { NumberAnimation { duration: BinetTheme.durationFast; easing.type: BinetTheme.easing } }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: BinetTheme.foreground
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator ? control.spacing : 0
        renderType: Text.NativeRendering
    }
}
