/*
 * BinSwitch v2 — 开关
 *
 * 滑块位移 + 色彩过渡动画；禁用态降低饱和。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

Switch {
    id: control

    // Qt Basic 样式的 implicitWidth 只算「内容 + padding」不含 indicator，
    // 而本控件的自定义 contentItem（空文本）宽仅 spacing，导致控件盒比
    // 40px 轨道窄 26px、轨道右端整体溢出控件盒（在卡片右缘直接越过边框）。
    // 这里显式补上 indicator 宽度：无文本时盒宽 = 轨道 + 左右 padding，
    // 有文本时再叠加 spacing + 文本宽。
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitIndicatorWidth + leftPadding + rightPadding,
                            text !== ""
                                ? implicitIndicatorWidth + spacing + implicitContentWidth
                                      + leftPadding + rightPadding
                                : 0)
    implicitHeight: BinTheme.controlHeightSm + 4
    spacing: BinTheme.spaceSm
    font.pixelSize: BinTheme.fontSize

    indicator: Rectangle {
        implicitWidth: 40
        implicitHeight: 22
        x: control.leftPadding
        y: control.height / 2 - height / 2
        radius: height / 2
        color: control.enabled && control.checked
               ? (control.hovered ? BinTheme.primaryHover : BinTheme.primary)
               : control.enabled ? (control.hovered ? BinTheme.secondaryHover : BinTheme.track)
               : BinTheme.track
        opacity: control.enabled ? 1.0 : 0.5

        Behavior on color { ColorAnimation { duration: BinTheme.durationNormal } }

        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: 2
            width: 18
            height: 18
            radius: 9
            color: control.checked ? BinTheme.handleColor : BinTheme.darkMode ? "#b8bfca" : "#ffffff"
            border.width: 1
            border.color: "#1a000000"

            Behavior on x { NumberAnimation { duration: BinTheme.durationNormal; easing.type: BinTheme.easing } }
            Behavior on color { ColorAnimation { duration: BinTheme.durationNormal } }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: BinTheme.foreground
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator ? control.spacing : 0
        renderType: Text.NativeRendering
    }
}
