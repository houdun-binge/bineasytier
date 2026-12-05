/*
 * BinetFrame v2 — 卡片容器
 *
 * 圆角面板 + 细描边；padding 语义与 SwbFrame 对齐。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

Frame {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftPadding + rightPadding, 100)
    implicitHeight: Math.max(implicitBackgroundHeight + topPadding + bottomPadding, 60)

    leftPadding: BinetTheme.cardPadding
    rightPadding: BinetTheme.cardPadding
    topPadding: BinetTheme.cardPadding
    bottomPadding: BinetTheme.cardPadding

    background: Rectangle {
        radius: BinetTheme.radiusLg
        color: BinetTheme.surface
        border.width: 1
        border.color: BinetTheme.border
    }
}
