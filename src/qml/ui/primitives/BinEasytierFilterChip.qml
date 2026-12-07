/*
 * 筛选芯片
 *
 * 日志页的级别筛选、总览页的运行状态筛选、标签行里的「全部标签」与单个标签，
 * 四处的交互完全一样：圆角块 + 悬浮浅底 + 选中强调底 + 12px 文字，
 * 原先各写一份，连高度都分裂成 30 与 28 两种。这里只留一份实现。
 *
 * 可选圆点用于「有语义色」的芯片（日志级别）；不需要时传默认值即可隐去。
 */
import QtQuick
import BinEasyTier

Rectangle {
    id: chip

    /// 芯片文字
    property string text: ""
    /// 是否选中
    property bool selected: false
    /// 选中时的强调色（日志级别用各自颜色，其余用主色）
    property color accent: BinEasytierTheme.primary
    /// 左侧圆点颜色；transparent 表示不显示圆点
    property color dotColor: "transparent"
    /// 芯片高度：工具条一行用 30，紧凑标签行用 28
    property int chipHeight: 30

    signal clicked()

    readonly property bool hasDot: chip.dotColor !== "transparent"

    implicitWidth: content.implicitWidth + 22
    implicitHeight: chip.chipHeight
    width: implicitWidth
    height: implicitHeight
    radius: BinEasytierTheme.radiusSm
    color: chip.selected
           ? BinEasytierTheme.withAlpha(chip.accent, 0.12)
           : (hover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.05) : "transparent")

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: chip.clicked()
    }

    Row {
        id: content

        anchors.centerIn: parent
        spacing: 5

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            visible: chip.hasDot
            width: 6
            height: 6
            radius: 3
            color: chip.dotColor
            opacity: chip.selected ? 1.0 : 0.45
        }

        BinEasytierLabel {
            anchors.verticalCenter: parent.verticalCenter
            text: chip.text
            font.pixelSize: 12
            font.weight: chip.selected ? Font.DemiBold : Font.Normal
            color: chip.selected ? chip.accent : BinEasytierTheme.mutedForeground
        }
    }
}
