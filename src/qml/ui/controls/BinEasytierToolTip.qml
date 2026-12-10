/*
 * BinEasytierToolTip v2 — 气泡提示
 *
 * T.ToolTip 是独立 Popup，不会像 ToolTip attached property 那样自动摆位；
 * 不设置 x/y 时会落在父项 (0,0)，直接压住按钮本身。这里统一按「父项正上方、
 * 水平居中」定位，并在贴近窗口边缘时向内收、上方放不下时翻到下方。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.ToolTip {
    id: control

    /* 声明处所在的父项；Popup 的 parent 即该 Item */
    readonly property Item anchorItem: parent as Item

    /* 气泡与锚点之间的间距 */
    readonly property int anchorGap: 8

    /* 与窗口边缘的最小留白 */
    readonly property int windowMargin: 4

    leftPadding: 10
    rightPadding: 10
    topPadding: 6
    bottomPadding: 6
    timeout: 2500

    /* T.ToolTip 只是模板基类，样式里的 implicit 尺寸不会带过来；
       不写这两行 Popup 会一直是 0x0：文字不裁剪地浮在外面，背景不可见。 */
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    font.pixelSize: BinEasytierTheme.fontSizeSm

    x: {
        if (!control.anchorItem)
            return 0
        const centered = Math.round((control.anchorItem.width - control.width) / 2)
        const win = control.anchorItem.Window.window
        if (!win)
            return centered
        // 锚点在窗口内容区的位置：把 Popup 局部坐标换算成窗口坐标后再夹取
        const origin = control.anchorItem.mapToItem(null, 0, 0)
        const minX = control.windowMargin - origin.x
        const maxX = win.width - control.windowMargin - control.width - origin.x
        return maxX >= minX ? Math.max(minX, Math.min(centered, maxX)) : centered
    }

    y: {
        if (!control.anchorItem)
            return 0
        const above = -control.height - control.anchorGap
        const win = control.anchorItem.Window.window
        if (!win)
            return above
        const origin = control.anchorItem.mapToItem(null, 0, 0)
        // 上方贴到窗口顶边时翻到锚点下方
        if (origin.y + above < control.windowMargin)
            return control.anchorItem.height + control.anchorGap
        return above
    }

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.darkMode ? "#2a313c" : "#25282e"
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: BinEasytierTheme.darkMode ? "#e6e9ee" : "#f2f4f7"
        wrapMode: Text.WordWrap
        renderType: Text.NativeRendering
    }
}
