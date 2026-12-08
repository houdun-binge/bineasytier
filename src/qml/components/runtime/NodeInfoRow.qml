/*
 * 在线节点行
 *
 * 两行信息：上行「类别色条 + 虚拟 IP + 主机名 + 类别标签 + 链路标签 + 延迟」，
 * 下行「协议 + 该节点累计收发」。行高固定、上行始终顶对齐，
 * 字段缺失（未测到延迟、无流量）时只隐藏元素而不改变行高，整列节奏才不会跳。
 *
 * 类别分段：本行若为所属类别段的首行（模型下发 startsSection），
 * 会在行体上方挂出 NodeSectionHeader。段头同属一个 delegate，
 * 因此滚动时不会被拆散，也不必依赖 ListView 的 section API
 * （section 只合并相邻同值行，全局延迟排序会把同一段切碎）。
 *
 * 作为 ListView 的 delegate 使用：required property 由视图按模型角色注入。
 */
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier

Item {
    id: root

    required property string virtualIp
    required property string hostname
    required property bool isLocalNode
    required property string nodeKind
    required property string nodeKindText
    required property int sectionCount
    required property bool startsSection
    required property string connectionTypeText
    required property string connectionTypeLevel
    required property string latencyText
    required property string latencyLevel
    required property bool showLatency
    required property string protocol
    required property string natTypeText
    required property real rxBytes
    required property real txBytes

    readonly property bool hasTraffic: rxBytes > 0 || txBytes > 0
    readonly property bool isServerRow: nodeKind === BinEasytierNodeKind.server
    /// 类别色：本机灰 / 用户 primary / 服务器 accent，与段头同源
    readonly property color kindColor: BinEasytierNodeKind.tint(nodeKind)
    /// 链路色：直连绿 / 中转橙，未知取弱前景
    readonly property color typeColor: levelColor(connectionTypeLevel)
    /// 公共服务器没有自己的虚拟 IP，daemon 会回 0.0.0.0；直接显示会被误读成真实地址
    readonly property string displayIp: (virtualIp === "" || virtualIp === "0.0.0.0") ? "—" : virtualIp
    /// 链路标签只对用户节点有意义：服务器行的类别标签本身就是「服务器」，重复一次无信息量
    readonly property bool showLinkBadge: !isServerRow && !isLocalNode && connectionTypeText !== ""

    function levelColor(level) {
        if (level === "green")
            return theme.statusGreen
        if (level === "orange")
            return theme.statusOrange
        if (level === "red")
            return theme.statusRed
        if (level === "blue")
            return theme.statusBlue
        return BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.15)
    }

    width: ListView.view ? ListView.view.width : implicitWidth
    height: body.height + (sectionHeader.visible ? sectionHeader.height : 0)

    Theme { id: theme }

    NodeSectionHeader {
        id: sectionHeader

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        visible: root.startsSection
        nodeKind: root.nodeKind
        nodeCount: root.sectionCount
    }

    Rectangle {
        id: body

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: sectionHeader.visible ? sectionHeader.bottom : parent.top
        height: 56
        radius: BinEasytierTheme.radiusSm
        color: hover.hovered
               ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.05)
               : BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.022)

        Behavior on color {
            ColorAnimation { duration: BinEasytierTheme.animationDuration }
        }

        HoverHandler {
            id: hover
        }

        // 类别色条：整列最左侧的连续色块，扫视时靠它区分段
        Rectangle {
            anchors.left: parent.left
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: parent.height - 14
            radius: 1.5
            color: BinEasytierTheme.withAlpha(root.kindColor, 0.55)
        }

        RowLayout {
            anchors.fill: parent
            // 内容左右基线：左侧让开 3px 类别色条（5 + 3 + 6），右侧与段头说明文字、
            // 标题行排序开关共用同一条右基线（spaceMd），三者必须一致，
            // 否则右端会依次错开 4~6px，看起来像文字超出卡片
            anchors.leftMargin: 14
            anchors.rightMargin: BinEasytierTheme.spaceMd
            anchors.topMargin: 9
            anchors.bottomMargin: 9
            spacing: BinEasytierTheme.spaceSm

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 1

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    // 虚拟 IP：等宽字体定宽，各行列对齐
                    BinEasytierLabel {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.preferredWidth: 96
                        text: root.displayIp
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        font.family: "monospace"
                        color: root.isServerRow ? BinEasytierTheme.mutedForeground
                                               : BinEasytierTheme.foreground
                        elide: Text.ElideRight
                    }

                    BinEasytierLabel {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        text: root.hostname
                        font.pixelSize: 12
                        color: BinEasytierTheme.mutedForeground
                        elide: Text.ElideRight
                    }

                    // 类别标签：本机 / 用户 / 服务器，图标 + 文字，配色来自单例
                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        height: 16
                        implicitWidth: kindBadgeLayout.implicitWidth + 12
                        radius: 4
                        color: BinEasytierTheme.withAlpha(root.kindColor, 0.12)

                        RowLayout {
                            id: kindBadgeLayout

                            anchors.centerIn: parent
                            spacing: 3

                            IconImage {
                                Layout.alignment: Qt.AlignVCenter
                                source: BinEasytierNodeKind.iconSource(root.nodeKind)
                                color: root.kindColor
                                sourceSize.width: 9
                                sourceSize.height: 9
                                width: 9
                                height: 9
                            }

                            BinEasytierLabel {
                                Layout.alignment: Qt.AlignVCenter
                                text: BinEasytierNodeKind.badgeText(root.nodeKind)
                                font.pixelSize: 10
                                color: root.kindColor
                            }
                        }
                    }

                    // 链路标签：直连 / 中转（仅用户节点）
                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        visible: root.showLinkBadge
                        height: 16
                        implicitWidth: linkLabel.implicitWidth + 12
                        radius: 4
                        color: BinEasytierTheme.withAlpha(root.typeColor, 0.16)

                        BinEasytierLabel {
                            id: linkLabel

                            anchors.centerIn: parent
                            text: root.connectionTypeText
                            font.pixelSize: 10
                            color: root.typeColor
                        }
                    }

                    // 延迟：绿(<60ms) / 橙(<200ms) / 红(>=200ms)，未知弱化
                    BinEasytierLabel {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.preferredWidth: 54
                        visible: root.showLatency
                        text: root.latencyText
                        font.pixelSize: 11
                        color: root.latencyLevel === "unknown"
                               ? BinEasytierTheme.mutedForeground
                               : root.levelColor(root.latencyLevel)
                        horizontalAlignment: Text.AlignRight
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    BinEasytierLabel {
                        visible: root.protocol !== ""
                        text: root.protocol
                        font.pixelSize: 10
                        color: BinEasytierTheme.mutedForeground
                    }

                    // NAT 类型：仅当 daemon 探测出结果时出现。
                    // 取 UDP 探测值（P2P 打洞走 UDP），UDP 缺失时才退回 TCP
                    BinEasytierLabel {
                        visible: root.natTypeText !== ""
                        text: qsTr("NAT %1").arg(root.natTypeText)
                        font.pixelSize: 10
                        color: BinEasytierTheme.mutedForeground
                    }

                    Item { Layout.fillWidth: true }

                    BinEasytierLabel {
                        visible: root.hasTraffic
                        text: qsTr("↓%1 ↑%2")
                              .arg(BinEasytierFormat.bytes(root.rxBytes))
                              .arg(BinEasytierFormat.bytes(root.txBytes))
                        font.pixelSize: 11
                        color: BinEasytierTheme.mutedForeground
                    }
                }
            }
        }
    }
}
