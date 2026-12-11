/*
 * BinEasytierScrollView v2 — 滚动容器
 *
 * 默认挂 BinEasytierScrollBar，contentWidth 铺满可视宽度（与 SwbScrollView 用法一致）。
 *
 * 注意：Qt Quick Controls 的 Basic ScrollView 把滚动条的定位/尺寸绑定写在它自带的
 * 默认 ScrollBar 实例上（parent / x / y / width / height / active）。直接替换成自定义
 * ScrollBar 时这些绑定会一并丢掉，滚动条会停在控件左上角、永远是 8×8 的隐式尺寸，
 * 内容溢出时还会在左上角露出一个 4×4 的悬浮手柄。这里必须把同样的绑定补回来。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

ScrollView {
    id: control

    ScrollBar.vertical: BinEasytierScrollBar {
        parent: control
        x: control.mirrored ? 0 : control.width - width
        y: control.topPadding
        height: control.availableHeight
        active: control.ScrollBar.horizontal.active
    }

    ScrollBar.horizontal: BinEasytierScrollBar {
        parent: control
        x: control.leftPadding
        y: control.height - height
        width: control.availableWidth
        active: control.ScrollBar.vertical.active
    }

    contentWidth: availableWidth
}
