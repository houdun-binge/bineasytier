/*
 * 单条日志行
 *
 * 等级圆点 + 等级名 + 时间 + 内容，条目之间用极浅分隔线。
 * 作为 LogPage 列表的 delegate：级别筛选、显示名与配色由页面注入
 * （等级表归页面所有），本组件只负责渲染与按筛选折叠自身。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: entry

    /* 由 model 注入的原始字段 */
    required property string timestamp
    required property string level
    required property string message

    /* 当前筛选级别；"all" 表示不过滤 */
    property string levelFilter: "all"
    /* 等级显示名与配色，由页面按等级表解析后注入 */
    property string levelName: ""
    property color levelTone: BinEasytierTheme.mutedForeground

    readonly property bool matchesFilter: entry.levelFilter === "all" || entry.levelFilter === level

    width: ListView.view ? ListView.view.width : implicitWidth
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
            color: entry.levelTone
        }

        BinEasytierLabel {
            text: entry.levelName
            font.pixelSize: 11
            font.weight: Font.DemiBold
            color: entry.levelTone
        }

        BinEasytierLabel {
            Layout.fillWidth: true
            text: entry.timestamp
            font.pixelSize: 11
            color: BinEasytierTheme.mutedForeground
            elide: Text.ElideRight
        }
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        Layout.leftMargin: 12
        text: entry.message
        font.pixelSize: 12
        color: BinEasytierTheme.foreground
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WrapAnywhere
    }

    BinEasytierDivider {
        Layout.topMargin: BinEasytierTheme.spaceSm
        Layout.bottomMargin: BinEasytierTheme.spaceSm
    }
}
