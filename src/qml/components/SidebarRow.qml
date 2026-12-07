/*
 * 侧边栏行
 *
 * 导航项、语言、主题三种行原先各写一份：圆角块 + 悬浮浅底 + 手型光标 +
 * 图标 + 13px 文字，只有高度（38 / 34）与配色略有差别。合并后一处实现，
 * 高度与文字弱化作参数。
 *
 * 图标位支持两种形态：给定 iconSource 用图标；否则用 letterText 占位
 * （主题「跟随系统」模式没有对应图标，用大写 A 表示）。
 */
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.impl
import BinEasyTier

Rectangle {
    id: row

    /// 图标资源；为空时改用 letterText
    property string iconSource: ""
    /// 无图标时的字母占位
    property string letterText: ""

    property string label: ""
    /// 选中态：主色强调底、图标与文字转主色、文字加粗
    property bool active: false
    /// 非选中态是否弱化文字（底部工具项用 true，导航项用 false）
    property bool muted: false

    /// 行高：导航项 38，底部工具项 34
    property int rowHeight: 38
    property int iconSize: 17
    /// 图标栅格化倍率：按屏幕 DPR 渲染，避免放大后发虚
    property real iconRatio: Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1

    signal clicked()

    readonly property color labelColor: row.active ? BinEasytierTheme.primary
                                       : row.muted ? BinEasytierTheme.mutedForeground
                                       : BinEasytierTheme.foreground
    readonly property color iconColor: row.active ? BinEasytierTheme.primary : BinEasytierTheme.mutedForeground
    readonly property bool hasIcon: row.iconSource !== ""

    Layout.fillWidth: true
    Layout.leftMargin: 10
    Layout.rightMargin: 10
    Layout.preferredHeight: row.rowHeight
    radius: BinEasytierTheme.radiusSm
    color: row.active ? BinEasytierTheme.withAlpha(BinEasytierTheme.primary, 0.10)
         : hover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.05)
         : "transparent"

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: row.clicked()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 11
        anchors.rightMargin: 8
        spacing: 10

        IconImage {
            Layout.alignment: Qt.AlignVCenter
            visible: row.hasIcon
            source: row.iconSource
            color: row.iconColor
            sourceSize.width: Math.ceil(row.iconSize * row.iconRatio)
            sourceSize.height: Math.ceil(row.iconSize * row.iconRatio)
            width: row.iconSize
            height: row.iconSize
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: false

            Behavior on color {
                ColorAnimation { duration: BinEasytierTheme.animationDuration }
            }
        }

        // 字母占位与图标同宽，保证同一列的行文字左缘对齐
        BinEasytierLabel {
            Layout.alignment: Qt.AlignVCenter
            visible: !row.hasIcon && row.letterText !== ""
            Layout.preferredWidth: row.iconSize
            text: row.letterText
            font.pixelSize: 15
            font.bold: true
            color: row.iconColor
            horizontalAlignment: Text.AlignHCenter
        }

        BinEasytierLabel {
            Layout.fillWidth: true
            text: row.label
            font.pixelSize: 13
            font.weight: row.active ? Font.DemiBold : Font.Normal
            color: row.labelColor
            elide: Text.ElideRight

            Behavior on color {
                ColorAnimation { duration: BinEasytierTheme.animationDuration }
            }
        }
    }
}
