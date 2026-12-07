/*
 * BinEasytierScrollBar v2 — 滚动条
 *
 * 悬浮胶囊：平时细窄半透明，悬停/拖动加宽变实。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

ScrollBar {
    id: control

    implicitWidth: hovered || pressed ? 10 : 8
    implicitHeight: hovered || pressed ? 10 : 8

    contentItem: Rectangle {
        implicitWidth: control.hovered || control.pressed ? 6 : 4
        implicitHeight: implicitWidth
        radius: width / 2
        color: control.pressed ? BinEasytierTheme.mutedForeground
             : control.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.mutedForeground, 0.7)
             : BinEasytierTheme.withAlpha(BinEasytierTheme.mutedForeground, 0.4)
        visible: control.size < 1.0

        Behavior on implicitWidth { NumberAnimation { duration: BinEasytierTheme.durationFast } }
        Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }
}
