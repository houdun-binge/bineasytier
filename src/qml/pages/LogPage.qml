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

    /* 分隔线颜色 */
    readonly property color dividerColor: SwbTheme.border
    /* 未选中筛选按钮的柔和背景色 */
    readonly property color mutedPanelColor: SwbTheme.secondary

    /* 根据日志级别字符串返回对应的主题颜色 */
    function levelColor(level) {
        if (level === "error")
            return appTheme.statusRed
        if (level === "warning")
            return appTheme.statusOrange
        return appTheme.statusGreen
    }

    /* 根据日志级别字符串返回对应的中文显示文本 */
    function levelText(level) {
        if (level === "error")
            return qsTr("错误")
        if (level === "warning")
            return qsTr("警告")
        return qsTr("信息")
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
        Card {
            Layout.fillWidth: true
            density: "tight"
            contentSpacing: 0

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceXs

                Repeater {
                    model: [
                        { label: qsTr("全部"), level: "all", color: SwbTheme.foreground },
                        { label: qsTr("信息"), level: "info", color: appTheme.statusGreen },
                        { label: qsTr("警告"), level: "warning", color: appTheme.statusOrange },
                        { label: qsTr("错误"), level: "error", color: appTheme.statusRed }
                    ]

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

                Item { Layout.fillWidth: true }

                SwbLabel {
                    text: qsTr("按等级过滤当前列表")
                    font.pixelSize: 11
                    color: SwbTheme.mutedForeground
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
                ColumnLayout {
                    visible: LogViewModel.count === 0
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 360)
                    spacing: SwbTheme.spaceSm

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 52
                        height: 52
                        radius: 16
                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.10)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/log.svg"
                            color: SwbTheme.primary
                            sourceSize.width: 22
                            sourceSize.height: 22
                            width: 22
                            height: 22
                            fillMode: Image.PreserveAspectFit
                        }
                    }

                    Item { Layout.preferredHeight: 2 }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("没有可显示的日志")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                        horizontalAlignment: Text.AlignHCenter
                    }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("当应用产生达到当前输出等级的日志时，会自动出现在这里。")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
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

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: SwbTheme.spaceSm
                            Layout.bottomMargin: SwbTheme.spaceSm
                            Layout.preferredHeight: 1
                            color: SwbTheme.withAlpha(root.dividerColor, 0.7)
                        }
                    }
                }
            }
        }
    }
}
