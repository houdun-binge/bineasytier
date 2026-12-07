/*
 * BinEasytierMenuItem v2 — 菜单项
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

    implicitHeight: BinEasytierTheme.controlHeightSm + 8

    leftPadding: 12
    rightPadding: 12
    spacing: BinEasytierTheme.spaceSm

    hoverEnabled: enabled
    font.pixelSize: BinEasytierTheme.fontSize
    opacity: enabled ? 1.0 : 0.5

    icon.width: BinEasytierTheme.iconSize
    icon.height: BinEasytierTheme.iconSize
    icon.color: isDestructive ? BinEasytierTheme.destructive : BinEasytierTheme.mutedForeground

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.isDestructive ? BinEasytierTheme.destructive : BinEasytierTheme.foreground
    }

    background: Rectangle {
        radius: BinEasytierTheme.radiusSm
        color: control.isDestructive && control.highlighted
               ? BinEasytierTheme.destructiveBg
               : control.highlighted ? BinEasytierTheme.surfaceHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }
}
