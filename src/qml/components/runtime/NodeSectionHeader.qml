/*
 * 在线节点分段标题
 *
 * 由该段首行渲染（NodeInfoRow 在 startsSection 为真时挂出），不是独立列表行，
 * 所以段头与首行在同一个 delegate 内，滚动时不会被拆开、也不需要 ListView section API。
 *
 * 组成：类别色图标 + 类别名 + 段内计数 + 右侧一句话说明 + 底部分隔线。
 * 文案、图标、配色全部来自 BinEasytierNodeKind 单例，与行内标签同源。
 */
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier

Item {
    id: header

    required property string nodeKind
    required property int nodeCount

    readonly property color kindColor: BinEasytierNodeKind.tint(nodeKind)

    implicitHeight: rowLayout.implicitHeight + BinEasytierTheme.spaceSm + 1 + BinEasytierTheme.spaceXs

    RowLayout {
        id: rowLayout

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: BinEasytierTheme.spaceXs
        // 右侧与行体内容同一基线：NodeInfoRow 的 body 右内边距是 spaceMd，
        // 段头若贴到委托右边缘，说明文字会比行内延迟/流量多出 12px，
        // 并顶到悬浮滚动条上，读起来像「超出范围」
        anchors.rightMargin: BinEasytierTheme.spaceMd
        spacing: BinEasytierTheme.spaceSm

        IconImage {
            Layout.alignment: Qt.AlignVCenter
            source: BinEasytierNodeKind.iconSource(header.nodeKind)
            color: header.kindColor
            sourceSize.width: 12
            sourceSize.height: 12
            width: 12
            height: 12
        }

        BinEasytierLabel {
            Layout.alignment: Qt.AlignVCenter
            text: BinEasytierNodeKind.title(header.nodeKind)
            font.pixelSize: 11
            font.weight: Font.DemiBold
            color: BinEasytierTheme.foreground
        }

        // 段内计数：与标题同色系浅底，弱于标题但比说明文字显眼
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: countLabel.implicitWidth + 10
            height: 15
            radius: 4
            color: BinEasytierTheme.withAlpha(header.kindColor, 0.12)

            BinEasytierLabel {
                id: countLabel

                anchors.centerIn: parent
                text: header.nodeCount
                font.pixelSize: 10
                color: header.kindColor
            }
        }

        // 说明文字自己吃掉剩余宽度并右对齐：早先用「空 Item 占位 + 自适应文字」，
        // 窄窗口下文字挤不进去时会越过委托右边缘被 ListView.clip 切掉；
        // 改成可收缩 + 右对齐后，空间不足只会省略号，永远不会溢出
        BinEasytierLabel {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            text: BinEasytierNodeKind.description(header.nodeKind)
            font.pixelSize: 10
            color: BinEasytierTheme.faintForeground
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
            visible: text !== ""
        }
    }

    // 分隔线：比卡片描边更淡，只负责切断段与段
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.07)
    }
}
