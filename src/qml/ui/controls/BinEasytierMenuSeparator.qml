/*
 * BinEasytierMenuSeparator v2 — 菜单分隔线
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.MenuSeparator {
    leftPadding: 8
    rightPadding: 8
    topPadding: 4
    bottomPadding: 4

    contentItem: Rectangle {
        implicitHeight: 1
        color: BinEasytierTheme.border
    }
}
