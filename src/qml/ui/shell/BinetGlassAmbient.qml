/*
 * BinetGlassAmbient — 柔光玻璃氛围层（模糊源）
 *
 * 不透明底色 + 数个主题色大色斑（blob），作为 BinetWindow 玻璃材质的
 * 模糊输入：BinetWindow 里经 ShaderEffectSource 快照后由 MultiEffect
 * 高斯模糊铺满窗口。本组件自身不可见（visible=false 仅作纹理源）。
 *
 * 色斑用主题 primary/accent 取色并随主题切换，全部静态布局，
 * 模糊输出因此只需在尺寸/主题变化时重算，稳态零 GPU 开销。
 */
import QtQuick
import BinEasyTier

Item {
    id: root

    /* 色斑布局（比例坐标，随窗口缩放）：x/y 为中心位置，s 为直径比例，o 不透明度 */
    readonly property var blobs: [
        { c: BinetTheme.primary,    x: 0.10, y: 0.20, s: 0.45, o: 0.26 },
        { c: BinetTheme.accent,     x: 0.64, y: 0.08, s: 0.34, o: 0.20 },
        { c: BinetTheme.glassBlob3, x: 0.78, y: 0.68, s: 0.48, o: 0.24 },
        { c: BinetTheme.primary,    x: 0.16, y: 0.88, s: 0.30, o: 0.18 },
        { c: BinetTheme.accent,     x: 0.44, y: 0.46, s: 0.22, o: 0.14 }
    ]

    /* 不透明底色：模糊输出的基色取色板原值（token 在 glass 模式已透明化，
       直接用会陷入 self-blend），主题切换时经 darkMode 派生刷新 */
    readonly property color baseColor: BinetTheme.darkMode ? "#121418" : "#f5f6f8"

    Rectangle {
        anchors.fill: parent
        color: root.baseColor
    }

    Repeater {
        model: root.blobs

        Rectangle {
            required property var modelData

            readonly property real d: Math.max(root.width, root.height) * modelData.s

            x: root.width * modelData.x - width / 2
            y: root.height * modelData.y - height / 2
            width: d
            height: d
            radius: d / 2
            color: modelData.c
            opacity: modelData.o
        }
    }
}
