/*
 * 面包屑返回按钮
 *
 * 「‹ 总览」样式的返回入口：hover 强调色反馈，点击发出 backRequested()。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

Rectangle {
    id: root

    implicitWidth: backRow.implicitWidth + 12
    implicitHeight: 22
    radius: 6
    color: backHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.06)
                             : "transparent"

    /* 返回文字（默认「总览」） */
    property string label: qsTr("总览")

    signal backRequested()

    Behavior on color {
        ColorAnimation { duration: SwbTheme.animationDuration }
    }

    HoverHandler {
        id: backHover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: root.backRequested()
    }

    Row {
        id: backRow

        anchors.centerIn: parent
        spacing: 3

        SwbLabel {
            anchors.verticalCenter: parent.verticalCenter
            text: "‹"
            font.pixelSize: 14
            color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
        }

        SwbLabel {
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            font.pixelSize: 12
            color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
        }
    }
}
