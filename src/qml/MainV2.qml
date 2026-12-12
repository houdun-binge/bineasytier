/*
 * MainV2 — BinEasytierUI v2 应用主窗口
 *
 * 无边框窗口壳（BinEasytierWindow）+ v2 侧边栏（BinEasytierSidebar）+ 旧 PageContainer +
 * 底部状态栏（BinEasytierStatusBar 过渡保留）。
 *
 * 与旧版壳的差异：
 *   - 无边框 + 自绘标题栏 + Windows 11 圆角
 *   - 侧边栏可折叠、v2 视觉
 *   - BinEasytierTheme.mode 跟随 SettingsViewModel.themeMode（v2 控件全部读 BinEasytierTheme）
 * 本文件是共享前端唯一入口（legacy Main.qml 已随 v2 转正移除）。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierWindow {
    id: root

    visible: false
    width: 1000
    height: 660
    // 最小宽度 ≥ 运行状态页底部工具栏的隐式宽（约 466）+ 左栏 248 + 边距：
    // Qt 布局不会把子项排到 implicitWidth 以下，压到更窄会整页右移越出卡片
    minimumWidth: 760
    minimumHeight: 440
    title: qsTr("BinEasyTier")

    // 首次显示时居中到屏幕；之后不再改写位置，避免托盘恢复时把用户拖动的位置冲掉
    property bool _centeredOnce: false
    onVisibleChanged: {
        if (visible && !_centeredOnce) {
            _centeredOnce = true
            x = (Screen.width - width) / 2
            y = (Screen.height - height) / 2
        }
    }

    // ==================== 主题模式跟随设置 ====================
    Component.onCompleted: {
        syncThemeMode()
        syncMaterialMode()
    }
    Connections {
        target: SettingsViewModel
        function onThemeModeChanged() { root.syncThemeMode() }
        function onUiMaterialChanged() { root.syncMaterialMode() }
    }
    function syncThemeMode() {
        BinEasytierTheme.mode = SettingsViewModel.themeMode === "dark" ? "dark"
                        : SettingsViewModel.themeMode === "light" ? "light"
                        : "system"
    }
    function syncMaterialMode() {
        BinEasytierTheme.materialMode = SettingsViewModel.uiMaterial === "glass" ? "glass"
                                : SettingsViewModel.uiMaterial === "frost" ? "frost" : "classic"
    }

    // ==================== 退出拦截占位（ExitPromptPolicy 接线在后续批次） ====================
    interceptClose: false

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            BinEasytierSidebar {
                id: sidebar

                objectName: "sidebar"
                // 宽度跟随侧栏自身的 implicitWidth（折叠态在组件内声明并带动画），
                // 外壳不再写死 64/200 —— 写死会让组件内的 Behavior 永不触发
                Layout.preferredWidth: sidebar.implicitWidth
                Layout.fillHeight: true

                onItemClicked: function(index) {
                    sidebar.currentIndex = index
                    pageContainer.currentIndex = index
                }
            }

            PageContainer {
                id: pageContainer

                objectName: "pageContainer"
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: 0
            }
        }

        BinEasytierDivider {}

        BinEasytierStatusBar {
            id: statusBar

            objectName: "statusBar"
            Layout.fillWidth: true
            connected: BackendStatusViewModel.connected
            connecting: BackendStatusViewModel.connecting
            statusText: BackendStatusViewModel.statusText
            // 文案留在本文件里翻译：QML 的翻译上下文是文件名
            versionText: qsTr("BinEasyTier v%1").arg(SettingsViewModel.frontendVersion)
            onReconnectRequested: BackendStatusViewModel.reconnect()
        }
    }

    // 全局错误弹窗：由 AppState 的 errorOccurred 信号驱动（旧组件过渡复用）
    BinEasytierMessageDialog {
        id: errorDialog
    }

    Connections {
        target: AppState
        function onErrorOccurred(message) {
            errorDialog.text = message
            errorDialog.open()
        }
    }

    // 剪贴板分享链接确认框：任何页面都可能触发，收在全局
    ClipboardImportDialog {
        id: clipboardImportDialog
    }

    Connections {
        target: ClipboardConfigWatcher
        function onConfigDetected(url, networkName) {
            clipboardImportDialog.present(url, networkName)
        }
    }
}
