/*
 * BinetSwitch v2 — 开关
 *
 * 滑块位移 + 色彩过渡动画；禁用态降低饱和。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

Switch {
    id: control

    implicitHeight: BinetTheme.controlHeightSm + 4
    spacing: BinetTheme.spaceSm
    font.pixelSize: BinetTheme.fontSize

    indicator: Rectangle {
        implicitWidth: 40
        implicitHeight: 22
        x: control.leftPadding
        y: control.height / 2 - height / 2
        radius: height / 2
        color: control.enabled && control.checked
               ? (control.hovered ? BinetTheme.primaryHover : BinetTheme.primary)
               : control.enabled ? (control.hovered ? BinetTheme.secondaryHover : BinetTheme.track)
               : BinetTheme.track
        opacity: control.enabled ? 1.0 : 0.5

        Behavior on color { ColorAnimation { duration: BinetTheme.durationNormal } }

        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: 2
            width: 18
            height: 18
            radius: 9
            color: control.checked ? BinetTheme.handleColor : BinetTheme.darkMode ? "#b8bfca" : "#ffffff"
            border.width: 1
            border.color: "#1a000000"

            Behavior on x { NumberAnimation { duration: BinetTheme.durationNormal; easing.type: BinetTheme.easing } }
            Behavior on color { ColorAnimation { duration: BinetTheme.durationNormal } }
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
