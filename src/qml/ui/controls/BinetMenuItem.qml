/*
 * BinetMenuItem v2 — 菜单项
 *
 * 直接扩展 QtQuick.Controls 的 MenuItem（Basic 样式底座），
 * 换皮不改行为；SwbMenuItem 同款写法，IconLabel 来自 Controls.impl。
 */
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Controls.impl
import BinEasyTier

MenuItem {
    id: control

    /* default | destructive：destructive 时文字与图标用危险色 */
    property string variant: "default"

    readonly property bool isDestructive: variant === "destructive"

    implicitHeight: BinetTheme.controlHeightSm + 8

    leftPadding: 12
    rightPadding: 12
    spacing: BinetTheme.spaceSm

    hoverEnabled: enabled
    font.pixelSize: BinetTheme.fontSize
    opacity: enabled ? 1.0 : 0.5

    icon.width: BinetTheme.iconSize
    icon.height: BinetTheme.iconSize
    icon.color: isDestructive ? BinetTheme.destructive : BinetTheme.mutedForeground

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.isDestructive ? BinetTheme.destructive : BinetTheme.foreground
    }

    background: Rectangle {
        radius: BinetTheme.radiusSm
        color: control.isDestructive && control.highlighted
               ? BinetTheme.destructiveBg
               : control.highlighted ? BinetTheme.surfaceHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinetTheme.durationFast } }
    }
}
