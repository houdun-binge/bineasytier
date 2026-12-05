/*
 * BinetMenu v2 — 弹出菜单
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.Menu {
    id: control

    implicitWidth: Math.max(contentWidth + leftPadding + rightPadding, 180)
    leftPadding: 4
    rightPadding: 4
    topPadding: 4
    bottomPadding: 4
    margins: 0

    background: Rectangle {
        radius: BinetTheme.radius
        color: BinetTheme.popover
        border.width: 1
        border.color: BinetTheme.border
    }

    contentItem: ListView {
        implicitHeight: contentHeight
        model: control.contentModel
        interactive: control.height < control.implicitHeight
        clip: true
    }

    delegate: BinetMenuItem {}
}
