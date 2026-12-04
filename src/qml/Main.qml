/* @brief 应用主窗口：QML 入口，负责窗口属性、侧边栏导航、页面容器切换和底部状态栏的整体布局 */
// 注意：若修改本文件布局，请同步更新 dde/DdeMain.qml（DDE 模式窗口壳）
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

// 主窗口：整个应用的 QML 入口
// 负责窗口属性、侧边栏、页面容器和底部状态栏的基本布局组合
/* @brief 根窗口：管理全局布局、页面切换和错误提示 */
Window {
    id: root

    // 初始不显示，由 main.cpp 根据普通启动或 --autostart 决定是否展示窗口。
    visible: false
    width: 960
    height: 640
    minimumWidth: 640
    minimumHeight: 420
    title: qsTr("BinEasyTier")

    // 首次显示时将窗口居中到屏幕
    onVisibleChanged: {
        if (visible) {
            x = (Screen.width - width) / 2
            y = (Screen.height - height) / 2
        }
    }

    // 与 Swb 控件试点页的页面底色保持一致，避免暗色模式下前后景割裂
    color: SwbTheme.background

    Theme { id: appTheme }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 左侧导航侧边栏
            Sidebar {
                id: sidebar

                Layout.preferredWidth: 180
                Layout.fillHeight: true
                currentIndex: 0

                // 侧边栏项点击 → 同步切换页面容器
                onItemClicked: function (index) {
                    sidebar.currentIndex = index;
                    pageContainer.currentIndex = index;
                }
            }

            // 右侧页面容器：封装页面切换动画
            PageContainer {
                id: pageContainer

                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: 0
            }
        }

        // 分隔线
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: SwbTheme.border
        }

        // 底部状态栏：显示后端连接状态，断连时整条转红并提供重连入口
        Rectangle {
            id: statusRoot

            readonly property bool connected: BackendStatusViewModel.connected
            readonly property bool connecting: BackendStatusViewModel.connecting
            readonly property bool disconnected: !connected && !connecting

            Layout.fillWidth: true
            height: 24
            // 正常走次级底色，断连时整条状态栏转红色告警底
            color: disconnected ? SwbTheme.withAlpha(appTheme.statusRed, 0.12)
                                : SwbTheme.secondary

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 6

                // 状态指示灯：已连接呼吸绿点 + 光晕扩散，连接中橙点闪烁，断连红点
                Item {
                    width: 14
                    height: 12

                    Rectangle {
                        id: statusGlow
                        anchors.centerIn: parent
                        width: 8
                        height: 8
                        radius: 4
                        color: statusDot.color
                        opacity: 0.30
                        visible: statusRoot.connected

                        // 光晕向外扩散一圈后立即回到原点，与呼吸节奏同步
                        SequentialAnimation on scale {
                            running: statusRoot.connected
                            loops: Animation.Infinite
                            alwaysRunToEnd: true
                            NumberAnimation { to: 2.4; duration: 1100; easing.type: Easing.OutQuad }
                            NumberAnimation { to: 1; duration: 0 }
                        }
                    }

                    Rectangle {
                        id: statusDot
                        anchors.centerIn: parent
                        width: 8
                        height: 8
                        radius: 4
                        color: statusRoot.connected ? appTheme.statusGreen
                             : statusRoot.connecting ? appTheme.statusOrange
                             : appTheme.statusRed

                        // 呼吸/闪烁：连接中与已连接时点亮节奏不同，断连时常亮
                        SequentialAnimation on opacity {
                            running: statusRoot.connected || statusRoot.connecting
                            loops: Animation.Infinite
                            alwaysRunToEnd: true
                            NumberAnimation { from: 1; to: 0.35; duration: 1100; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 0.35; to: 1; duration: 1100; easing.type: Easing.InOutSine }
                        }
                    }
                }

                // 连接状态文本：断连时整条转红
                Label {
                    text: BackendStatusViewModel.statusText
                    font.pixelSize: 11
                    color: statusRoot.disconnected ? appTheme.statusRed : SwbTheme.foreground
                }

                // 弹簧占位，把版本号推到右侧
                Item { Layout.fillWidth: true }

                // 重连入口：仅断连时出现，点击立即发起一次重连
                Rectangle {
                    visible: statusRoot.disconnected
                    radius: 4
                    height: 18
                    width: reconnectLabel.implicitWidth + 16

                    color: reconnectArea.containsMouse
                           ? SwbTheme.withAlpha(appTheme.statusRed, 0.20)
                           : SwbTheme.withAlpha(appTheme.statusRed, 0.10)
                    border.color: SwbTheme.withAlpha(appTheme.statusRed, 0.45)
                    border.width: 1

                    SwbLabel {
                        id: reconnectLabel
                        anchors.centerIn: parent
                        text: qsTr("重新连接")
                        font.pixelSize: 11
                        color: appTheme.statusRed
                    }

                    MouseArea {
                        id: reconnectArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: BackendStatusViewModel.reconnect()
                    }
                }

                // 版本标识：BinEasyTier + 前端版本号
                Label {
                    text: qsTr("BinEasyTier v%1").arg(SettingsViewModel.frontendVersion)
                    font.pixelSize: 11
                    color: SwbTheme.mutedForeground
                    visible: !statusRoot.disconnected
                }
            }
        }
    }

    // 全局错误弹窗：由 AppState 的 errorOccurred 信号驱动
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
