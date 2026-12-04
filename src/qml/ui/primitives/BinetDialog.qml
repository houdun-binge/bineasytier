/*
 * 对话框基座
 *
 * 统一三件在项目里反复出现的事：挂到 Overlay、居中、宽度按窗口收敛。
 * 内容与按钮由使用方通过默认子项和 DialogButtonBox 提供，基座不预设布局，
 * 避免为了一个特例再套一层壳。
 *
 * preferredWidth 是理想宽度；窗口窄于该宽度加边距时自动收窄，
 * 保证对话框在小窗口下不会溢出屏幕外。
 */
import QtQuick
import QtQuick.Controls
import SwbControls

SwbDialog {
    id: root

    /* 理想宽度，窗口过窄时按窗口宽度收敛 */
    property int preferredWidth: 520

    /* 与窗口边缘保留的最小间隙 */
    readonly property int edgeGap: 48

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(root.preferredWidth, (parent ? parent.width : root.preferredWidth) - root.edgeGap)
    padding: SwbTheme.spaceLg
}
