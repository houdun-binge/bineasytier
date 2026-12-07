/* @file DdeMain.qml
 * @brief DDE 模式应用主窗口（BUILD_WITH_DDE=ON 时由 main.cpp 加载）：DTK ApplicationWindow + TitleBar
 *
 * 相对 Main.qml：根窗口与标题栏走 DTK；页面容器、侧边栏、状态栏、错误弹窗逻辑等价。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import org.deepin.dtk
import org.deepin.dtk 1.0 as D

ApplicationWindow {
    id: root

    // 初始不显示，由 main.cpp 根据普通启动或 --autostart 决定是否展示窗口
    visible: false
    width: 700
    height: 480
    minimumWidth: 500
    minimumHeight: 300
    title: qsTr("BinEasyTier")

    color: palette.window

    // 需显式声明窗口按钮标志；启用 DTK 客户端侧装饰（避免系统标题栏叠加）
    flags: Qt.Window | Qt.WindowTitleHint | Qt.WindowMinMaxButtonsHint | Qt.WindowCloseButtonHint

    DWindow.enabled: true
    // 圆角随系统主题（< 0 时取 dtk 默认 12）
    DWindow.windowRadius: D.DTK.platformTheme.windowRadius < 0 ? 12 : D.DTK.platformTheme.windowRadius
    DWindow.shadowColor: Qt.rgba(0, 0, 0, 0.15)

    Theme { id: appTheme }

    header: Item {
        id: headerArea
        height: titleBar.height + 1

        TitleBar {
            id: titleBar
            title: root.title

            // 标题栏抽屉菜单：主题/帮助/关于/退出
            menu: Menu {
                ThemeMenu { }

                MenuSeparator { }

                MenuItem {
                    text: qsTr("帮助")
                    onTriggered: Qt.openUrlExternally("https://bineasytier.cn/docs-home")
                }

                AboutAction {
                    text: qsTr("关于")
                    aboutDialog: AppAboutDialog { }
                }

                MenuSeparator { }

                QuitAction { }
            }

            // 系统主题无 BinEasyTier 图标，用 leftContent 展示应用内嵌图标
            leftContent: Image {
                source: "qrc:/icons/bineasytier.png"
                sourceSize: Qt.size(24, 24)
                fillMode: Image.PreserveAspectFit
                smooth: true
            }
        }

        // 额头与内容之间的分割线（TitleBar 内置分隔线为透明色）
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.15)
        }
    }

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

                Layout.preferredWidth: 56
                Layout.fillHeight: true
                currentIndex: 0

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
            color: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.15)
        }

        // 底部状态栏：显示后端连接状态，断连时整条转红并提供重连入口（逻辑与 Main.qml 等价）
        Rectangle {
            id: statusRoot

            readonly property bool connected: BackendStatusViewModel.connected
            readonly property bool connecting: BackendStatusViewModel.connecting
            readonly property bool disconnected: !connected && !connecting

            Layout.fillWidth: true
            height: 24
            // 正常走次级底色，断连时整条状态栏转红色告警底
            color: disconnected ? Qt.rgba(1.0, 0.25, 0.25, 0.14) : palette.alternateBase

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
                    color: statusRoot.disconnected ? appTheme.statusRed : palette.windowText
                }

                Item { Layout.fillWidth: true }

                // 重连入口：仅断连时出现，点击立即发起一次重连
                Rectangle {
                    visible: statusRoot.disconnected
                    radius: 4
                    height: 18
                    width: reconnectLabel.implicitWidth + 16

                    color: reconnectArea.containsMouse
                           ? Qt.rgba(1.0, 0.25, 0.25, 0.22)
                           : Qt.rgba(1.0, 0.25, 0.25, 0.10)
                    border.color: Qt.rgba(1.0, 0.25, 0.25, 0.45)
                    border.width: 1

                    Label {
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
            }
        }
    }

    // 全局错误弹窗：由 AppState 的 errorOccurred 信号驱动，逻辑与 Main.qml 等价
    ErrorDialog {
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
