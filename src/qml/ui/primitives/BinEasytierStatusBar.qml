/*
 * 底部状态栏
 *
 * 指示灯 + 状态文本 + 断连时的重连入口 + 右侧版本号。
 * 状态全部由调用方传入，组件不读任何单例：这样它能在离屏测试里单独渲染，
 * 也免得「主窗口状态栏」与「某个 ViewModel」绑死。
 *
 * 指示灯三种形态：
 *   已连接 —— 绿点呼吸 + 外圈光晕扩散
 *   连接中 —— 橙点闪烁
 *   已断开 —— 红点常亮，整条状态栏转红底并让出重连按钮
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    /* 后端是否已连接 */
    property bool connected: false
    /* 后端是否正在连接 */
    property bool connecting: false
    /* 状态文案，由调用方按语言给 */
    property string statusText: ""
    /* 右侧版本标识，留空则不占位 */
    property string versionText: ""

    /* 用户点击「重新连接」 */
    signal reconnectRequested()

    readonly property bool disconnected: !connected && !connecting

    implicitHeight: 24
    // 正常走次级底色，断连时整条转红告警底
    color: disconnected ? BinEasytierTheme.withAlpha(theme.statusRed, 0.12) : BinEasytierTheme.secondary

    Theme { id: theme }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 8
        spacing: 6

        // 状态指示灯
        Item {
            width: 14
            height: 12

            // 光晕：向外扩散一圈后立即回到原点，与呼吸节奏同步
            Rectangle {
                id: statusGlow

                anchors.centerIn: parent
                width: 8
                height: 8
                radius: 4
                color: statusDot.color
                opacity: 0.30
                visible: root.connected

                SequentialAnimation on scale {
                    running: root.connected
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
                color: root.connected ? theme.statusGreen
                     : root.connecting ? theme.statusOrange
                     : theme.statusRed

                // 已连接与连接中的节奏不同，断连时常亮
                SequentialAnimation on opacity {
                    running: root.connected || root.connecting
                    loops: Animation.Infinite
                    alwaysRunToEnd: true

                    NumberAnimation { from: 1; to: 0.35; duration: 1100; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.35; to: 1; duration: 1100; easing.type: Easing.InOutSine }
                }
            }
        }

        Label {
            text: root.statusText
            font.pixelSize: 11
            color: root.disconnected ? theme.statusRed : BinEasytierTheme.foreground
        }

        // 弹簧占位：把版本号推到右侧
        Item { Layout.fillWidth: true }

        // 重连入口：仅断连时出现
        Rectangle {
            visible: root.disconnected
            radius: 4
            height: 18
            width: reconnectLabel.implicitWidth + 16
            color: reconnectArea.containsMouse
                   ? BinEasytierTheme.withAlpha(theme.statusRed, 0.20)
                   : BinEasytierTheme.withAlpha(theme.statusRed, 0.10)
            border.width: 1
            border.color: BinEasytierTheme.withAlpha(theme.statusRed, 0.45)

            BinEasytierLabel {
                id: reconnectLabel

                anchors.centerIn: parent
                text: qsTr("重新连接")
                font.pixelSize: 11
                color: theme.statusRed
            }

            MouseArea {
                id: reconnectArea

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.reconnectRequested()
            }
        }

        // 版本标识：与重连按钮互斥，断连时让位给「重新连接」
        Label {
            visible: !root.disconnected && root.versionText !== ""
            text: root.versionText
            font.pixelSize: 11
            color: BinEasytierTheme.mutedForeground
        }
    }
}
