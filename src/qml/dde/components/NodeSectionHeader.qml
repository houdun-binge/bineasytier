/* @file NodeSectionHeader.qml (DDE)
 * @brief 在线节点分段标题（DDE/DTK 版）：类别色点 + 类别名 + 段内计数 + 一句话说明 + 底部分隔线
 *
 * 由段首行在同一个 delegate 内挂出（模型下发 startsSection），不使用 ListView 的
 * section API：section 只合并相邻同值行，全局延迟排序一旦把同类节点打散就会把段切碎，
 * 而段头同属一个 delegate 时滚动不会被拆开。
 *
 * 属性名用 kind 而非 nodeKind：delegate 里 nodeKind 是模型注入的角色名，
 * 同名会形成 `nodeKind: nodeKind` 的自引用绑定。
 *
 * 为什么不复用 ui/BinEasytierNodeKind：ui/ 树只在 BUILD_WITH_DDE=OFF 时编入，
 * 两棵前端树整树二选一（见根 CMakeLists 的 QML 源注释），DDE 构建下该单例不存在。
 * 因此本文件按同一套措辞与配色语义独立实现，改动时两处需同步。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Item {
    id: header

    /* 类别键：local / user / server，由 NodeInfoModel 的 nodeKind 角色下发 */
    required property string kind
    /* 该段节点数，由 sectionCount 角色下发 */
    required property int nodeCount

    Theme {
        id: appTheme
    }

    readonly property color kindColor: tint(kind)

    // 上 6px + 下行 5px + 分隔线 1px
    implicitHeight: row.implicitHeight + 12

    function withAlpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }

    /* 类别配色：本机弱化、用户取 DTK 高亮色、服务器取状态蓝，语义与主线一致 */
    function tint(k) {
        if (k === "server")
            return appTheme.statusBlue
        if (k === "local")
            return Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.55)
        return palette.highlight
    }

    function title(k) {
        if (k === "server")
            return qsTr("服务器节点")
        if (k === "local")
            return qsTr("本机")
        return qsTr("用户节点")
    }

    function description(k) {
        if (k === "server")
            return qsTr("公共入口与中继")
        if (k === "local")
            return qsTr("本机虚拟地址")
        return qsTr("其他设备")
    }

    RowLayout {
        id: row

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 6
        anchors.rightMargin: 2
        spacing: 6

        // 类别色点：小尺寸避免与段内卡片争夺注意力
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 6
            height: 6
            radius: 3
            color: header.kindColor
        }

        Label {
            Layout.alignment: Qt.AlignVCenter
            text: header.title(header.kind)
            font.pixelSize: 12
            font.bold: true
        }

        // 段内计数：同色系浅底徽章
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: countLabel.implicitWidth + 10
            height: 15
            radius: 4
            color: header.withAlpha(header.kindColor, 0.16)

            Label {
                id: countLabel

                anchors.centerIn: parent
                text: header.nodeCount
                font.pixelSize: 10
                color: header.kindColor
            }
        }

        // 说明文字自己吃掉剩余宽度并右对齐：窗口收窄时只会省略号，不会溢出到滚动条上
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            text: header.description(header.kind)
            font.pixelSize: 10
            color: palette.placeholderText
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
        color: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.08)
    }
}
