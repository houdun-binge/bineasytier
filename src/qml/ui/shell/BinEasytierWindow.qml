/*
 * BinEasytierWindow v2 — 无边框应用窗口壳
 *
 * Windows 下 flags: FramelessWindowHint，自绘标题栏（拖拽 / 双击最大化 /
 * 最小化 / 最大化还原 / 关闭）。圆角仅在 Windows 11 生效（系统支持），旧系统方角。
 *
 * 用法：
 *   BinEasytierWindow {
 *       contentItem 的默认子项即页面区域
 *       signal closeRequested 由外部决定是否真的关闭（拦截退出确认）
 *   }
 *
 * 注意：真正关闭仍走 Window.close()；拦截退出逻辑由主壳 Connections 处理，
 * 本组件只发 closeRequested，默认直接 close()。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Window
import BinEasyTier

Window {
    id: root

    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    /* 关闭按钮点击；默认行为为直接关闭，外部可覆盖 onClosed 语义 */
    signal closeRequested()
    property bool interceptClose: false

    onClosing: function(close) {
        if (interceptClose) {
            close.accepted = false
            root.closeRequested()
        }
    }

    /* 标题栏右侧附加内容槽（主题切换按钮等） */
    default property alias contentData: pageArea.data
    property alias titleBarExtras: titleBarExtras.data

    /* 标题栏高度 */
    readonly property int titleBarHeight: 40

    // ============ 窗体圆角容器 ============
    Rectangle {
        id: chrome

        anchors.fill: parent
        radius: canRound ? BinEasytierTheme.radiusLg : 0
        // 玻璃材质下 chrome 本体透明，由底部氛围模糊层提供背景
        color: BinEasytierTheme.glass ? "transparent" : BinEasytierTheme.background
        border.width: 1
        border.color: BinEasytierTheme.border

        // Windows 11 圆角检测：由 main.cpp 根据系统版本注入
        // context property BinEasytierWindowRounded（未注入时视为不支持）
        readonly property bool canRound: typeof BinEasytierWindowRounded !== "undefined" && BinEasytierWindowRounded

        // ============ 半透明材质氛围层 ============
        // 色斑场景（隐藏）→ MultiEffect 高斯模糊铺满窗口。
        // 场景静态布局，稳态不重模糊；磨砂形态模糊更重（雾面），
        // 柔光玻璃较轻（透出色斑）。Win11 系统圆角裁掉直角溢出，
        // Win10 方角窗口无溢出问题。
        //
        // 基色垫层：模糊输出在边缘有 alpha 衰减带，不垫色会透出
        // 真实桌面（壁纸文字鬼影）；垫上不透明表面色后衰减带与
        // 基色平滑融合。
        Rectangle {
            anchors.fill: parent
            color: BinEasytierTheme.palette.background
            visible: BinEasytierTheme.glass
        }

        BinEasytierGlassAmbient {
            id: glassAmbient

            // 源外扩 128px：让模糊在窗口边缘仍有完整采样数据
            anchors.fill: parent
            anchors.margins: -128
            visible: false
        }

        // 模糊纹理缓存：氛围源是静态布局，稳态不需要每帧重模糊。
        // live:false 把逐帧 grabToTexture 降为显式调度，仅在
        // 尺寸/主题/材质变化时重采样一次，像素结果一致。
        ShaderEffectSource {
            id: ambientCache

            sourceItem: glassAmbient
            live: false
            recursive: false
            smooth: true
            visible: BinEasytierTheme.glass

            Component.onCompleted: scheduleUpdate()
            onWidthChanged: scheduleUpdate()
            onHeightChanged: scheduleUpdate()

            Connections {
                target: BinEasytierTheme
                function onModeChanged() { ambientCache.scheduleUpdate() }
                function onDarkModeChanged() { ambientCache.scheduleUpdate() }
                function onMaterialModeChanged() { ambientCache.scheduleUpdate() }
            }
        }

        MultiEffect {
            anchors.fill: parent
            source: ambientCache
            blurEnabled: true
            blur: 1.0
            blurMax: BinEasytierTheme.frost ? 96 : 64
            visible: BinEasytierTheme.glass
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ==================== 自绘标题栏 ====================
            Rectangle {
                id: titleBar

                Layout.fillWidth: true
                Layout.preferredHeight: root.titleBarHeight
                color: "transparent"

                // 拖拽移动 + 双击最大化
                DragHandler {
                    target: null
                    onActiveChanged: {
                        if (active)
                            root.startSystemMove()
                    }
                }
                TapHandler {
                    gesturePolicy: TapHandler.DragThreshold
                    onDoubleTapped: root.toggleMaximize()
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: BinEasytierTheme.spaceLg
                    anchors.rightMargin: BinEasytierTheme.spaceSm
                    spacing: BinEasytierTheme.spaceSm

                    BinEasytierLabel {
                        text: root.title
                        variant: "default"
                        font.pixelSize: BinEasytierTheme.fontH3
                        Layout.fillWidth: true
                    }

                    Item {
                        id: titleBarExtras
                        Layout.fillWidth: false
                        implicitWidth: childrenRect.width
                        implicitHeight: childrenRect.height
                    }

                    // ---- 窗口控制按钮 ----
                    BinEasytierTitleBarButton {
                        kind: "minimize"
                        onClicked: root.showMinimized()
                    }
                    BinEasytierTitleBarButton {
                        kind: root.visibility === Window.Maximized ? "restore" : "maximize"
                        onClicked: root.toggleMaximize()
                    }
                    BinEasytierTitleBarButton {
                        kind: "close"
                        onClicked: {
                            if (root.interceptClose)
                                root.closeRequested()
                            else
                                root.close()
                        }
                    }
                }
            }

            // ==================== 页面区域 ====================
            Item {
                id: pageArea
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }
    }

    function toggleMaximize() {
        if (visibility === Window.Maximized)
            root.showNormal()
        else
            root.showMaximized()
    }
}
