/*
 * 在线节点行
 *
 * 两行信息：上行「色点 + 虚拟 IP + 主机名 + 类型标记 + 延迟」，
 * 下行「协议 + 该节点累计收发」。行高固定、上行始终顶对齐，
 * 字段缺失（未测到延迟、无流量）时只隐藏元素而不改变行高，整列节奏才不会跳。
 *
 * 作为 ListView 的 delegate 使用：required property 由视图按模型角色注入。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: row

    required property string virtualIp
    required property string hostname
    required property bool isLocalNode
    required property string connectionTypeText
    required property string connectionTypeLevel
    required property string latencyText
    required property string latencyLevel
    required property bool showLatency
    required property string protocol
    required property real rxBytes
    required property real txBytes

    readonly property bool hasTraffic: rxBytes > 0 || txBytes > 0
    /// 连接类型色：直连绿 / 中转橙 / 服务器蓝，未知取弱前景
    readonly property color typeColor: levelColor(connectionTypeLevel)

    function levelColor(level) {
        if (level === "green")
            return theme.statusGreen
        if (level === "orange")
            return theme.statusOrange
        if (level === "red")
            return theme.statusRed
        if (level === "blue")
            return theme.statusBlue
        return BinetTheme.withAlpha(BinetTheme.foreground, 0.15)
    }

    width: ListView.view ? ListView.view.width : implicitWidth
    height: 56
    radius: BinetTheme.radiusSm
    color: hover.hovered
           ? BinetTheme.withAlpha(BinetTheme.foreground, 0.05)
           : BinetTheme.withAlpha(BinetTheme.foreground, 0.022)

    Behavior on color {
        ColorAnimation { duration: BinetTheme.animationDuration }
    }

    Theme { id: theme }

    HoverHandler {
        id: hover
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 9
        anchors.bottomMargin: 9
        spacing: BinetTheme.spaceSm

        Rectangle {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 5
            width: 7
            height: 7
            radius: 4
            color: row.isLocalNode ? BinetTheme.withAlpha(BinetTheme.foreground, 0.35) : row.typeColor
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 1

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                // 虚拟 IP：等宽字体定宽，各行列对齐
                BinetLabel {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: 96
                    text: row.virtualIp
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    font.family: "monospace"
                    color: BinetTheme.foreground
                    elide: Text.ElideRight
                }

                BinetLabel {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    text: row.hostname
                    font.pixelSize: 12
                    color: BinetTheme.mutedForeground
                    elide: Text.ElideRight
                }

                // 类型标记：本机用弱前景，其他按连接类型着色
                Rectangle {
                    Layout.alignment: Qt.AlignVCenter
                    height: 16
                    width: typeLabel.implicitWidth + 12
                    radius: 4
                    color: row.isLocalNode
                           ? BinetTheme.withAlpha(BinetTheme.foreground, 0.10)
                           : BinetTheme.withAlpha(row.typeColor, 0.16)

                    BinetLabel {
                        id: typeLabel

                        anchors.centerIn: parent
                        text: row.isLocalNode ? qsTr("本机") : row.connectionTypeText
                        font.pixelSize: 10
                        color: row.isLocalNode ? BinetTheme.mutedForeground : row.typeColor
                    }
                }

                // 延迟：绿(<60ms) / 橙(<200ms) / 红(>=200ms)，未知弱化
                BinetLabel {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: 54
                    visible: row.showLatency
                    text: row.latencyText
                    font.pixelSize: 11
                    color: row.latencyLevel === "unknown"
                           ? BinetTheme.mutedForeground
                           : row.levelColor(row.latencyLevel)
                    horizontalAlignment: Text.AlignRight
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                BinetLabel {
                    visible: row.protocol !== ""
                    text: row.protocol
                    font.pixelSize: 10
                    color: BinetTheme.mutedForeground
                }

                Item { Layout.fillWidth: true }

                BinetLabel {
                    visible: row.hasTraffic
                    text: qsTr("↓%1 ↑%2")
                          .arg(BinetFormat.bytes(row.rxBytes))
                          .arg(BinetFormat.bytes(row.txBytes))
                    font.pixelSize: 11
                    color: BinetTheme.mutedForeground
                }
            }
        }
    }
}
