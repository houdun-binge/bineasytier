/*
 * 空状态
 *
 * 列表或面板没有内容时的占位：圆角图标底 + 标题 + 说明，可再追加一个操作。
 * 这段结构（52 见方圆角底、22 图标、14/12 两级字号、内容宽度上限 360）
 * 原本在日志页、收藏页、运行状态页各抄了一遍，尺寸与间距逐渐就不一致了。
 *
 * 用法：调用方只给 anchors.centerIn 与三段文案，需要操作时用 extraContent：
 *   BinEasytierEmptyState {
 *       anchors.centerIn: parent
 *       icon: "qrc:/icons/log.svg"
 *       title: qsTr("暂无日志")
 *       hint: qsTr("网络运行后，daemon 输出的日志会实时滚动显示在这里。")
 *       extraContent: BinEasytierButton { Layout.alignment: Qt.AlignHCenter; text: "..." }
 *   }
 */
import QtQuick
import QtQuick.Layouts
// IconImage：按 DPR 栅格化并按 color 着色的图标，与 Sidebar / NetworkOverview 一致
import QtQuick.Controls.impl
import BinEasyTier

ColumnLayout {
    id: root

    /* 图标资源地址，留空则不显示图标底 */
    property string icon: ""
    /* 主标题，留空则不占位 */
    property string title: ""
    /* 补充说明，留空则不占位 */
    property string hint: ""

    /* 内容宽度上限：窄窗口下不溢出，宽窗口下不把说明拉成一行长文 */
    property int maxWidth: 360

    /* 追加内容（通常是主操作按钮），排在最下方 */
    property alias extraContent: extraArea.data

    readonly property int badgeSize: 52
    readonly property int iconSize: 22

    width: parent ? Math.min(parent.width, root.maxWidth) : root.maxWidth
    spacing: BinEasytierTheme.spaceSm

    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        visible: root.icon !== ""
        width: root.badgeSize
        height: root.badgeSize
        radius: 16
        color: BinEasytierTheme.withAlpha(BinEasytierTheme.primary, 0.10)

        IconImage {
            anchors.centerIn: parent
            source: root.icon
            color: BinEasytierTheme.primary
            sourceSize.width: root.iconSize
            sourceSize.height: root.iconSize
            width: root.iconSize
            height: root.iconSize
            fillMode: Image.PreserveAspectFit
        }
    }

    // 图标底与标题之间留一点呼吸，其余间距统一走 spacing
    Item {
        visible: root.icon !== ""
        Layout.preferredHeight: 2
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        visible: root.title !== ""
        text: root.title
        font.pixelSize: 14
        font.bold: true
        color: BinEasytierTheme.foreground
        horizontalAlignment: Text.AlignHCenter
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        visible: root.hint !== ""
        text: root.hint
        font.pixelSize: 12
        color: BinEasytierTheme.mutedForeground
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }

    /* 追加内容容器：没有子项时高度为 0 */
    ColumnLayout {
        id: extraArea
        Layout.fillWidth: true
        spacing: BinEasytierTheme.spaceSm
    }
}
