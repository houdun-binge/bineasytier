/*
 * BinEasytierTabBar v2 — 标签栏
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.TabBar {
    id: control

    /* 兼容旧 API："line"（底部指示线风格，当前唯一视觉） */
    property string variant: "line"

    implicitWidth: Math.max(implicitBackgroundWidth + leftPadding + rightPadding,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: 38

    spacing: BinEasytierTheme.spaceSm

    contentItem: ListView {
        model: control.contentModel
        implicitWidth: contentWidth
        implicitHeight: 38
        currentIndex: control.currentIndex
        spacing: control.spacing
        orientation: ListView.Horizontal
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.AutoFlickIfNeeded
        snapMode: ListView.SnapToItem
        clip: true
    }

    background: Rectangle {
        implicitHeight: 1
        color: BinEasytierTheme.border
        anchors.bottom: parent.bottom
    }
}
