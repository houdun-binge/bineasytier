/*
 * BinEasytierNavRow — v2 侧边栏导航行
 *
 * 图标 + 文字；选中态用 accent 胶囊 + 左侧指示条，悬停浮起。
 * collapsed 模式只显示图标，悬停出 BinEasytierToolTip。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    property string iconSource: ""
    property string label: ""
    property bool active: false
    property bool collapsed: false

    signal clicked()

    implicitWidth: 200
    implicitHeight: 38
    radius: BinEasytierTheme.radius
    color: active ? BinEasytierTheme.sidebarActive
         : hovered ? BinEasytierTheme.sidebarHover : "transparent"

    Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationFast } }

    // 悬停状态（MouseArea 持有）
    readonly property bool hovered: mouseArea.containsMouse

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 10

        // 选中指示条
        Rectangle {
            Layout.preferredWidth: 3
            Layout.preferredHeight: 16
            Layout.alignment: Qt.AlignVCenter
            radius: 1.5
            color: root.active ? BinEasytierTheme.primary : "transparent"

            Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationNormal } }
        }

        Image {
            Layout.preferredWidth: 17
            Layout.preferredHeight: 17
            Layout.alignment: Qt.AlignVCenter
            source: root.iconSource
            sourceSize.width: 34
            sourceSize.height: 34
            fillMode: Image.PreserveAspectFit
            smooth: true
            opacity: root.active ? 1.0 : 0.75
        }

        BinEasytierLabel {
            text: root.label
            font.pixelSize: BinEasytierTheme.fontSize
            color: root.active ? BinEasytierTheme.foreground : BinEasytierTheme.mutedForeground
            visible: !root.collapsed
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    // 折叠态气泡提示
    BinEasytierToolTip {
        visible: root.collapsed && root.hovered && root.label.length > 0
        text: root.label
    }
}
