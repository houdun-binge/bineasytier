/*
 * 可编辑列表的单个条目
 *
 * 一份行结构服务于配置表单里的三个列表编辑器（通用字符串列表 / 服务器地址 /
 * 代理子网）：悬停浅色反馈 + 行底分隔线 + 主文与可选副文 + 编辑/删除按钮。
 * 这三个编辑器原先各自内联了一份几乎相同的 delegate，行高或文案细节一改就要改三处。
 *
 * 差异全部收在属性里：
 *   itemText        主文本
 *   itemSubtitle    副文本（空则不占位），如「协议: tcp, udp」
 *   emphasized      主文本加粗，如带公钥的服务器地址
 *   rowHeight       行高（单行 38 / 双行 42）
 *
 * 交互通过信号交给使用方处理，本组件不碰数据。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    /* 在列表中的索引，编辑/删除回调时用于定位 */
    required property int itemIndex
    /* 主文本 */
    required property string itemText

    /* 副文本：为空时完全不占高度 */
    property string itemSubtitle: ""
    /* 主文本是否加粗 */
    property bool emphasized: false
    /* 行高：单行 38，带副文本 42 */
    property int rowHeight: 38

    signal editRequested(int index)
    signal removeRequested(int index)

    width: parent ? parent.width : 200
    height: root.rowHeight
    color: rowHover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.04) : "transparent"
    radius: BinEasytierTheme.radiusSm

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    HoverHandler {
        id: rowHover
    }

    /* 行底分隔线：最后一行不画 */
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: BinEasytierTheme.border
        visible: root.itemIndex < (parent.ListView.view ? parent.ListView.view.count - 1 : 0)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: BinEasytierTheme.spaceSm
        anchors.rightMargin: BinEasytierTheme.spaceXs
        spacing: BinEasytierTheme.spaceXs

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            BinEasytierLabel {
                Layout.fillWidth: true
                text: root.itemText
                font.bold: root.emphasized
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }

            BinEasytierLabel {
                Layout.fillWidth: true
                visible: root.itemSubtitle !== ""
                text: root.itemSubtitle
                color: BinEasytierTheme.mutedForeground
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        BinEasytierIconButton {
            source: "qrc:/icons/edit.svg"
            onClicked: root.editRequested(root.itemIndex)
        }

        BinEasytierIconButton {
            source: "qrc:/icons/delete.svg"
            onClicked: root.removeRequested(root.itemIndex)
        }
    }
}
