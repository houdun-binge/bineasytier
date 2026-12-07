/*
 * BinEasytierMenu v2 — 弹出菜单
 *
 * 直接扩展 QtQuick.Controls 的 Menu（Basic 样式底座），圆角 popover 外观。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

Menu {
    id: control

    implicitWidth: Math.max(contentWidth + leftPadding + rightPadding, 180)
    leftPadding: 4
    rightPadding: 4
    topPadding: 4
    bottomPadding: 4
    margins: 0

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.popover
        border.width: 1
        border.color: BinEasytierTheme.border
    }

    delegate: BinEasytierMenuItem {}
}
