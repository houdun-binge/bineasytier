/*
 * BinMenuItem v2 — 菜单项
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

    implicitHeight: BinTheme.controlHeightSm + 8

    leftPadding: 12
    rightPadding: 12
    spacing: BinTheme.spaceSm

    hoverEnabled: enabled
    font.pixelSize: BinTheme.fontSize
    opacity: enabled ? 1.0 : 0.5

    icon.width: BinTheme.iconSize
    icon.height: BinTheme.iconSize
    icon.color: isDestructive ? BinTheme.destructive : BinTheme.mutedForeground

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.isDestructive ? BinTheme.destructive : BinTheme.foreground
    }

    background: Rectangle {
        radius: BinTheme.radiusSm
        color: control.isDestructive && control.highlighted
               ? BinTheme.destructiveBg
               : control.highlighted ? BinTheme.surfaceHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinTheme.durationFast } }
    }
}
