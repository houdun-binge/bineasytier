/*
 * BinetMenuItem v2 — 菜单项
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.MenuItem {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: BinetTheme.controlHeightSm + 6

    leftPadding: 12
    rightPadding: 12
    spacing: BinetTheme.spaceSm

    font.pixelSize: BinetTheme.fontSize

    icon.width: BinetTheme.iconSize
    icon.height: BinetTheme.iconSize

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: BinetTheme.foreground
        icon.color: BinetTheme.mutedForeground
    }

    background: Rectangle {
        radius: BinetTheme.radiusSm
        color: control.highlighted ? BinetTheme.surfaceHover : "transparent"
    }
}
