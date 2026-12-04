/* @brief 运行日志页面：展示应用运行日志，支持按级别筛选（全部/信息/警告/错误）和清空操作，Swb 控件试点页 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/* @brief 日志页面根容器，包含筛选栏和日志列表 */
Rectangle {
    id: root

    color: SwbTheme.background
    /* 当前日志级别筛选条件：all/info/warning/error */
    property string levelFilter: "all"

    /* 筛选条与条目配色共用这张表：级别 -> 显示名 + 主题色 */
    readonly property var levelOptions: [
        { level: "all", label: qsTr("全部"), color: SwbTheme.foreground },
        { level: "info", label: qsTr("信息"), color: appTheme.statusGreen },
        { level: "warning", label: qsTr("警告"), color: appTheme.statusOrange },
        { level: "error", label: qsTr("错误"), color: appTheme.statusRed }
    ]

    /* 取级别对应的表项；未知级别返回 null */
    function optionFor(level) {
        for (let i = 0; i < root.levelOptions.length; ++i) {
            if (root.levelOptions[i].level === level)
                return root.levelOptions[i]
        }
        return null
    }

    /* 根据日志级别字符串返回对应的主题颜色 */
    function levelColor(level) {
        const option = root.optionFor(level)
        return option ? option.color : SwbTheme.mutedForeground
    }

    /* 根据日志级别字符串返回对应的中文显示文本 */
    function levelText(level) {
        const option = root.optionFor(level)
        return option ? option.label : level
    }

    Theme { id: appTheme }

    // 页面加载时从数据库读取日志
    Component.onCompleted: LogViewModel.loadLogs()

    // 主布局
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SwbTheme.spaceXl
        spacing: SwbTheme.spaceLg

        // ==================== 页面标题 ====================
        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                text: qsTr("运行日志")
                font.pixelSize: 22
                font.bold: true
                color: SwbTheme.foreground
            }

            SwbLabel {
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
                text: qsTr("已保存 %1 / %2").arg(LogViewModel.count).arg(SettingsViewModel.maxLogEntries)
                font.pixelSize: 12
                color: SwbTheme.mutedForeground
            }

            Item { Layout.fillWidth: true }

            SwbButton {
                variant: "outline"
                text: qsTr("清空日志")
                enabled: LogViewModel.count > 0
                onClicked: LogViewModel.clearLogs()
            }
        }

        // ==================== 级别筛选 ====================
        // 芯片组随内容收窄成一条工具条，不再通栏留白
        Card {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignLeft
            density: "tight"
            contentSpacing: 0

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceXs

                Repeater {
                    model: root.levelOptions

                    delegate: Rectangle {
                        id: filterChip

                        property bool selected: root.levelFilter === modelData.level

                        Layout.preferredWidth: chipText.implicitWidth + 22
                        Layout.preferredHeight: 30
                        radius: SwbTheme.radiusSm
                        color: selected
                               ? SwbTheme.withAlpha(SwbTheme.primary, 0.12)
                               : (chipHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                                    : "transparent")

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        HoverHandler {
                            id: chipHover
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: root.levelFilter = modelData.level
                        }

                        Row {
                            anchors.centerIn: parent
                            spacing: 5

                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 6
                                height: 6
                                radius: 3
                                color: modelData.color
                                opacity: filterChip.selected ? 1.0 : 0.45
                            }

                            SwbLabel {
                                id: chipText
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.label
                                font.pixelSize: 12
                                font.weight: filterChip.selected ? Font.DemiBold : Font.Normal
                                color: filterChip.selected ? modelData.color : SwbTheme.mutedForeground
                            }
                        }
                    }
                }
            }
        }

        // ==================== 日志内容 ====================
        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            density: "roomy"
            contentSpacing: 0

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // 无日志时的空状态提示
                BinetEmptyState {
                    anchors.centerIn: parent
                    visible: LogViewModel.count === 0
                    icon: "qrc:/icons/log.svg"
                    title: qsTr("没有可显示的日志")
                    hint: qsTr("当应用产生达到当前输出等级的日志时，会自动出现在这里。")
                }

                // 日志列表视图
                ListView {
                    id: logListView

                    visible: LogViewModel.count > 0
                    anchors.fill: parent
                    clip: true
                    model: LogViewModel

                    ScrollBar.vertical: SwbScrollBar {}

                    // 单条日志：等级圆点 + 时间 + 内容，条目之间用极浅分隔线
                    delegate: ColumnLayout {
                        id: logEntry

                        required property string timestamp
                        required property string level
                        required property string message

                        readonly property bool matchesFilter: root.levelFilter === "all" || root.levelFilter === level

                        width: logListView.width
                        height: matchesFilter ? implicitHeight : 0
                        visible: matchesFilter
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Rectangle {
                                Layout.alignment: Qt.AlignVCenter
                                width: 6
                                height: 6
                                radius: 3
                                color: root.levelColor(level)
                            }

                            SwbLabel {
                                text: root.levelText(level)
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: root.levelColor(level)
                            }

                            SwbLabel {
                                Layout.fillWidth: true
                                text: timestamp
                                font.pixelSize: 11
                                color: SwbTheme.mutedForeground
                                elide: Text.ElideRight
                            }
                        }

                        SwbLabel {
                            Layout.fillWidth: true
                            Layout.leftMargin: 12
                            text: message
                            font.pixelSize: 12
                            color: SwbTheme.foreground
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.WrapAnywhere
                        }

                        BinetDivider {
                            Layout.topMargin: SwbTheme.spaceSm
                            Layout.bottomMargin: SwbTheme.spaceSm
                        }
                    }
                }
            }
        }
    }
}
