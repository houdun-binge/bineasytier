/*
 * MainV2 — BinetUI v2 应用主窗口
 *
 * 无边框窗口壳（BinetWindow）+ v2 侧边栏（BinetSidebar）+ 旧 PageContainer +
 * 底部状态栏（BinetStatusBar 过渡保留）。
 *
 * 与 Main.qml 的差异：
 *   - 无边框 + 自绘标题栏 + Windows 11 圆角
 *   - 侧边栏可折叠、v2 视觉
 *   - BinetTheme.mode 跟随 SettingsViewModel.themeMode（v2 控件全部读 BinetTheme）
 * 旧版 Main.qml 保留：main.cpp 按 BINET_UI_V2=1 环境变量选择加载本文件。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinetWindow {
    id: root

    visible: false
    width: 1000
    height: 660
    // 最小宽度 ≥ 运行状态页底部工具栏的隐式宽（约 466）+ 左栏 248 + 边距：
    // Qt 布局不会把子项排到 implicitWidth 以下，压到更窄会整页右移越出卡片
    minimumWidth: 760
    minimumHeight: 440
    title: qsTr("BinEasyTier")

    // 首次显示时居中到屏幕
    onVisibleChanged: {
        if (visible) {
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
        BinetTheme.mode = SettingsViewModel.themeMode === "dark" ? "dark"
                        : SettingsViewModel.themeMode === "light" ? "light"
                        : "system"
    }
    function syncMaterialMode() {
        BinetTheme.materialMode = SettingsViewModel.uiMaterial === "glass" ? "glass"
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

            BinetSidebar {
                id: sidebar

                objectName: "sidebar"
                Layout.preferredWidth: sidebar.collapsed ? 64 : 200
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

        BinetDivider {}

        BinetStatusBar {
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
    BinetMessageDialog {
        id: errorDialog
    }

    Connections {
        target: AppState
        function onErrorOccurred(message) {
            errorDialog.text = message
            errorDialog.open()
        }
    }
}
