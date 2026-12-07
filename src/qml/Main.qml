/*
 * 应用主窗口
 *
 * 布局只有三块：左侧导航 + 右侧页面容器 + 底部状态栏。
 * 状态栏的指示、重连与版本号都在 BinEasytierStatusBar 里，本文件只负责把
 * ViewModel 的状态喂给它。若改布局，请同步 dde/DdeMain.qml（DDE 模式窗口壳）。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import BinEasyTier

Window {
    id: root

    // 初始不显示，由 main.cpp 按普通启动或 --autostart 决定是否展示
    visible: false
    width: 960
    height: 640
    minimumWidth: 760
    minimumHeight: 420
    title: qsTr("BinEasyTier")

    // 首次显示时居中到屏幕
    onVisibleChanged: {
        if (visible) {
            x = (Screen.width - width) / 2
            y = (Screen.height - height) / 2
        }
    }

    // 与页面底色一致，避免暗色模式下前后景割裂；
    // 玻璃材质下窗口底色取不透明原值（其上由氛围模糊层铺背景）
    color: BinEasytierTheme.glass ? BinEasytierTheme.palette.background : BinEasytierTheme.background

    // ============ 半透明材质氛围层（glass/frost 时可见） ============
    BinEasytierGlassAmbient {
        id: glassAmbient

        // 源外扩 128px：防止窗口边缘模糊衰减透出真实桌面
        anchors.fill: parent
        anchors.margins: -128
        visible: false
    }

    MultiEffect {
        anchors.fill: parent
        source: glassAmbient
        blurEnabled: true
        blur: 1.0
        blurMax: BinEasytierTheme.frost ? 96 : 64
        visible: BinEasytierTheme.glass
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Sidebar {
                id: sidebar

                objectName: "sidebar"
                Layout.preferredWidth: 180
                Layout.fillHeight: true
                currentIndex: 0

                // 侧边栏项点击 → 同步切换页面容器
                onItemClicked: function (index) {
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
            // 文案留在本文件里翻译：QML 的翻译上下文是文件名，搬走会让既有 .ts 失配
            versionText: qsTr("BinEasyTier v%1").arg(SettingsViewModel.frontendVersion)
            onReconnectRequested: BackendStatusViewModel.reconnect()
        }
    }

    // 全局错误弹窗：由 AppState 的 errorOccurred 信号驱动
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
}
