/*
 * BinEasytierFrame v2 — 卡片容器
 *
 * 圆角面板 + 细描边；padding 语义与 SwbFrame 对齐。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

Frame {
    id: control

    /* 隐式尺寸必须以 contentItem（内容布局）为准：
       background 是三个 anchors.fill 的 Rectangle，implicit 尺寸为 0，
       若按 background 计算，卡片高度会塌缩到 padding，内容全部溢出 */
    implicitWidth: Math.max(implicitContentWidth + leftPadding + rightPadding,
                            implicitBackgroundWidth + leftPadding + rightPadding, 100)
    implicitHeight: Math.max(implicitContentHeight + topPadding + bottomPadding,
                             implicitBackgroundHeight + topPadding + bottomPadding, 60)

    leftPadding: BinEasytierTheme.cardPadding
    rightPadding: BinEasytierTheme.cardPadding
    topPadding: BinEasytierTheme.cardPadding
    bottomPadding: BinEasytierTheme.cardPadding

    background: Rectangle {
        radius: BinEasytierTheme.radiusLg
        color: BinEasytierTheme.surface
        border.width: 1
        // 玻璃材质用加强描边提升半透明卡片的轮廓清晰度
        border.color: BinEasytierTheme.glass ? BinEasytierTheme.glassBorder : BinEasytierTheme.border

        // 玻璃材质：顶部 1px 高光线，模拟光从上方打在玻璃面板的反射
        Rectangle {
            visible: BinEasytierTheme.glass
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 1
            anchors.leftMargin: parent.radius
            anchors.rightMargin: parent.radius
            height: 1
            color: BinEasytierTheme.glassSheen
        }
    }
}
