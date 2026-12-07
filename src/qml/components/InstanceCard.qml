/*
 * 配置卡片行
 *
 * 实例列表的一行：状态点 + 名称 / 副行 + 悬浮快捷操作 + 圆形启停按钮。
 * 选中态用浅强调色底 + 描边，运行态用状态色（绿/橙/红/灰）表达。
 *
 * 作为 ListView 的 delegate：required property 由视图按 ConfigListModel 的
 * 角色注入（instanceName / displayName / running / runState / isExternal /
 * virtualIp / nodeCount / latencyMs）。选中与复制反馈由调用方传入 ——
 * 组件不读任何单例，这样才能单独渲染验证。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: card

    required property string instanceName
    required property string displayName
    required property bool running
    required property int runState
    required property bool isExternal
    required property string virtualIp
    required property int nodeCount
    required property int latencyMs

    /// 是否为当前编辑的配置
    property bool isSelected: false
    /// 刚复制过本行 IP：副行改显示「已复制 ✓」
    property bool ipCopied: false

    /// 点击行（左键或右键都会先选中）
    signal activated()
    /// 点击圆形启停按钮（调用方按 running 决定启还是停）
    signal powerToggled()
    signal renameClicked()
    signal deleteClicked()
    /// 点击虚拟 IP 要求复制
    signal ipClicked()

    /// 显示名缺失时退回实例名
    readonly property string labelText: displayName || instanceName
    /// 启动/停止过渡期间禁止重复启停（ConfigRunState: Starting=1, Stopping=3）
    readonly property bool isBusy: runState === 1 || runState === 3
    /// 运行=绿，过渡=橙，错误=红，停止=灰
    readonly property color statusColor: runState === 4 ? theme.statusRed
         : isBusy ? theme.statusOrange
         : running ? theme.statusGreen
         : BinEasytierTheme.mutedForeground
    /// 完整状态文案，区分启动/停止过渡与错误
    readonly property string statusText: {
        if (isExternal)
            return qsTr("外部实例")
        if (runState === 1)
            return qsTr("启动中…")
        if (runState === 3)
            return qsTr("停止中…")
        if (runState === 4)
            return qsTr("运行错误")
        return qsTr("未运行")
    }
    /// 选中态整卡是 accent 底色，muted 灰字压在上面对比不足，副行统一提亮
    readonly property color subTextColor: isSelected
         ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.72)
         : BinEasytierTheme.mutedForeground

    width: ListView.view ? ListView.view.width : implicitWidth
    height: 60
    radius: BinEasytierTheme.radiusSm
    color: isSelected
           ? BinEasytierTheme.accent
           : (hover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.035) : "transparent")
    border.width: 1
    border.color: isSelected ? BinEasytierTheme.ring : "transparent"

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }
    Behavior on border.color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    Theme { id: theme }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        onClicked: function (mouse) {
            card.activated()
            // 外部实例没有重命名/删除语义，不弹右键菜单
            if (mouse.button === Qt.RightButton && !card.isExternal)
                contextMenu.popup()
        }

        onPressAndHold: {
            card.activated()
            if (!card.isExternal)
                contextMenu.popup()
        }

        BinEasytierMenu {
            id: contextMenu

            BinEasytierMenuItem {
                text: qsTr("重命名")
                onTriggered: card.renameClicked()
            }

            BinEasytierMenuItem {
                text: qsTr("删除")
                variant: "destructive"
                onTriggered: card.deleteClicked()
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        spacing: 8

        // 状态点：运行中加一圈淡光晕，一眼区分在线项
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 7
            height: 7
            radius: 4
            color: card.statusColor

            Rectangle {
                anchors.centerIn: parent
                width: 15
                height: 15
                radius: 8
                visible: card.running && !card.isBusy && card.runState !== 4
                color: BinEasytierTheme.withAlpha(card.statusColor, 0.18)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            // 允许被压缩到隐式宽度以下：否则副行长文本（IP · 节点 · 延迟）会把
            // 右侧的悬浮操作区与启停圆钮一起挤出卡片右缘（被裁剪不可见、无法停止）
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: 1

            BinEasytierLabel {
                Layout.fillWidth: true
                text: card.labelText
                font.pixelSize: 13
                font.weight: card.isSelected ? Font.DemiBold : Font.Normal
                color: BinEasytierTheme.foreground
                elide: Text.ElideRight
            }

            // 副行：运行中显示 IP / 节点 / 延迟，未运行显示状态文案
            RowLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 6

                BinEasytierLabel {
                    visible: !card.running
                    text: card.statusText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    // 未运行时只有「错误 / 过渡」两态需要着色，与状态点同源
                    color: card.statusColor
                }

                // 虚拟 IP：点击复制，复制后短暂显示确认（空间不足时优先被省略）
                BinEasytierLabel {
                    visible: card.running && card.virtualIp !== ""
                    text: card.ipCopied ? qsTr("已复制 ✓") : card.virtualIp
                    font.pixelSize: 11
                    color: card.ipCopied ? theme.statusGreen : card.subTextColor
                    elide: Text.ElideRight
                    Layout.fillWidth: true

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: card.ipClicked()
                    }
                }

                // 节点数 / 最快延迟
                BinEasytierLabel {
                    visible: card.running
                    text: {
                        const parts = []
                        if (card.nodeCount > 1)
                            parts.push(qsTr("%1 节点").arg(card.nodeCount))
                        if (card.latencyMs >= 0)
                            parts.push(qsTr("%1ms").arg(card.latencyMs))
                        return parts.join(" · ")
                    }
                    font.pixelSize: 11
                    color: card.subTextColor
                    elide: Text.ElideRight
                }

                Item { Layout.fillWidth: true }
            }
        }

        // 悬浮快捷操作：定宽占位，仅淡入淡出。
        // 不用 visible 折叠，否则 hover 时按钮插入布局会把右侧启停按钮挤走，
        // 鼠标停在启停按钮上时点击会落到别处（误触删除）
        Item {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 50
            Layout.preferredHeight: 22
            opacity: hover.hovered && !card.isExternal ? 1.0 : 0.0

            Behavior on opacity {
                NumberAnimation { duration: BinEasytierTheme.animationDuration }
            }

            Row {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6

                BinEasytierRowAction {
                    source: "qrc:/icons/edit.svg"
                    tooltip: qsTr("重命名")
                    rowHovered: hover.hovered
                    activeTint: BinEasytierTheme.primary
                    glyph: 13
                    dimension: 22
                    enabled: hover.hovered
                    onClicked: card.renameClicked()
                }

                BinEasytierRowAction {
                    source: "qrc:/icons/delete.svg"
                    tooltip: qsTr("删除")
                    rowHovered: hover.hovered
                    activeTint: BinEasytierTheme.destructive
                    glyph: 13
                    dimension: 22
                    enabled: hover.hovered
                    onClicked: card.deleteClicked()
                }
            }
        }

        // 圆形启停按钮：描边圆环 + 播放/停止图标
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 30
            height: 30
            radius: 15
            opacity: card.isBusy ? 0.5 : 1.0
            color: powerHover.hovered
                   ? BinEasytierTheme.withAlpha(card.running ? theme.statusRed : BinEasytierTheme.primary, 0.12)
                   : BinEasytierTheme.popover
            border.width: 1
            border.color: powerHover.hovered || card.running
                          ? BinEasytierTheme.withAlpha(card.running ? theme.statusRed : BinEasytierTheme.primary, 0.55)
                          : BinEasytierTheme.border

            Behavior on color {
                ColorAnimation { duration: BinEasytierTheme.animationDuration }
            }
            Behavior on border.color {
                ColorAnimation { duration: BinEasytierTheme.animationDuration }
            }

            IconImage {
                anchors.centerIn: parent
                source: card.running ? "qrc:/icons/stop.svg" : "qrc:/icons/play.svg"
                color: card.running ? theme.statusRed : BinEasytierTheme.primary
                sourceSize.width: 13
                sourceSize.height: 13
                width: 13
                height: 13
                fillMode: Image.PreserveAspectFit
            }

            HoverHandler {
                id: powerHover
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                enabled: !card.isBusy
                onTapped: card.powerToggled()
            }
        }
    }
}
