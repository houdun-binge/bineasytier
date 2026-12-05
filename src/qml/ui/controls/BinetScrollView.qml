/*
 * BinetScrollView v2 — 滚动容器
 *
 * 默认挂 BinetScrollBar，contentWidth 铺满可视宽度（与 SwbScrollView 用法一致）。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

ScrollView {
    id: control

    ScrollBar.vertical: BinetScrollBar {}
    ScrollBar.horizontal: BinetScrollBar {}

    contentWidth: availableWidth
}
