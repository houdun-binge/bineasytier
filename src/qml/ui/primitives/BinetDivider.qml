/*
 * 分隔线
 *
 * 卡片内分组用的 1px 细线。颜色统一取边框色 70% 不透明度——这个数值原本在
 * 每个分组之间各写一遍，改一次要翻整个文件。
 *
 * 用法：作为 ColumnLayout 的直接子项即可，自动横向撑满。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

Rectangle {
    Layout.fillWidth: true
    Layout.preferredHeight: 1
    color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
}
