/*
 * BinEasytierGlassAmbient — 半透明材质氛围层（模糊源）
 *
 * 不透明底色 + 数个主题色大色斑（blob），作为 BinEasytierWindow 半透明材质的
 * 模糊输入：BinEasytierWindow 里由 MultiEffect 高斯模糊铺满窗口。
 * 本组件自身不可见（visible=false 仅作纹理源）。
 *
 * 两种形态随 BinEasytierTheme.materialMode 切换：
 *   - 柔光玻璃（glass）：少量大色斑、不透明度较高，色块感更明显
 *   - 清透磨砂（frost)：色斑更多、更小、更淡，掺中性白雾斑，
 *     整体呈均匀清透的磨砂雾面；基色也略提亮
 *
 * 色斑用主题 primary/accent 取色并随主题切换，全部静态布局，
 * 模糊输出因此只需在尺寸/主题变化时重算，稳态零 GPU 开销。
 */
import QtQuick
import BinEasyTier

Item {
    id: root

    readonly property bool frost: BinEasytierTheme.frost

    /* 柔光玻璃色斑布局（比例坐标，随窗口缩放）：x/y 为中心位置，s 为直径比例，o 不透明度 */
    readonly property var glassBlobs: [
        { c: "primary",   x: 0.10, y: 0.20, s: 0.45, o: 0.26 },
        { c: "accent",    x: 0.64, y: 0.08, s: 0.34, o: 0.20 },
        { c: "blob3",     x: 0.78, y: 0.68, s: 0.48, o: 0.24 },
        { c: "primary",   x: 0.16, y: 0.88, s: 0.30, o: 0.18 },
        { c: "accent",    x: 0.44, y: 0.46, s: 0.22, o: 0.14 }
    ]

    /* 清透磨砂色斑：数量翻倍、尺寸收敛、不透明度压到 0.07~0.13，
       并掺三块中性白雾斑让模糊输出更均匀；深浅色共用同一布局 */
    readonly property var frostBlobs: [
        { c: "primary",   x: 0.12, y: 0.16, s: 0.38, o: 0.13 },
        { c: "accent",    x: 0.70, y: 0.10, s: 0.30, o: 0.10 },
        { c: "blob3",     x: 0.82, y: 0.62, s: 0.40, o: 0.12 },
        { c: "primary",   x: 0.18, y: 0.84, s: 0.28, o: 0.09 },
        { c: "accent",    x: 0.48, y: 0.42, s: 0.22, o: 0.08 },
        { c: "#ffffff",             x: 0.32, y: 0.28, s: 0.34, o: 0.10 },
        { c: "#ffffff",             x: 0.90, y: 0.32, s: 0.24, o: 0.08 },
        { c: "#ffffff",             x: 0.06, y: 0.56, s: 0.30, o: 0.07 }
    ]

    readonly property var blobs: frost ? frostBlobs : glassBlobs

    /* 色斑取值延后到委托里绑定：数组在单例初始化早期求值时主题 token 可能还是
       undefined（会刷 "Unable to assign [undefined] to QColor"），按名字取色后
       委托的 color 绑定会跟随主题切换自动重算。 */
    function blobColor(kind) {
        if (kind === "primary")
            return BinEasytierTheme.primary
        if (kind === "accent")
            return BinEasytierTheme.accent
        if (kind === "blob3")
            return BinEasytierTheme.glassBlob3
        return kind
    }

    /* 不透明底色：模糊输出的基色取色板原值（token 在半透明材质下已透明化，
       直接用会陷入 self-blend），主题切换时经 darkMode 派生刷新；
       磨砂形态基色略提亮，配合更淡的色斑呈现"清透" */
    readonly property color baseColor: frost
        ? (BinEasytierTheme.darkMode ? "#161920" : "#f7f8fa")
        : (BinEasytierTheme.darkMode ? "#121418" : "#f5f6f8")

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
            color: root.blobColor(modelData.c)
            opacity: modelData.o
        }
    }
}
