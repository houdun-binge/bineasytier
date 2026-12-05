/*
 * BinetTabButton v2 — 标签按钮
 *
 * 选中态：前景变主色 + 底部滑动指示条。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.TabButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: 38

    leftPadding: 14
    rightPadding: 14
    spacing: BinetTheme.spaceSm

    font.pixelSize: BinetTheme.fontSize
    font.weight: checked ? Font.DemiBold : Font.Medium

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.checked ? BinetTheme.primary : BinetTheme.mutedForeground
        icon.color: control.checked ? BinetTheme.primary : BinetTheme.mutedForeground
    }

    background: Item {
        // 底部滑动指示条
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            width: control.checked ? control.contentItem.width : 0
            height: 2
            radius: 1
            color: BinetTheme.primary

            Behavior on width { NumberAnimation { duration: BinetTheme.durationNormal; easing.type: BinetTheme.easing } }
        }
    }
}
