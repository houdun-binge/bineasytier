/*
 * BinNavRow — v2 侧边栏导航行
 *
 * 图标 + 文字；选中态用 accent 胶囊 + 左侧指示条，悬停浮起。
 * collapsed 模式只显示图标，悬停出 BinToolTip。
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
    radius: BinTheme.radius
    color: active ? BinTheme.sidebarActive
         : hovered ? BinTheme.sidebarHover : "transparent"

    Behavior on color { ColorAnimation { duration: BinTheme.durationFast } }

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
            color: root.active ? BinTheme.primary : "transparent"

            Behavior on color { ColorAnimation { duration: BinTheme.durationNormal } }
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

        BinLabel {
            text: root.label
            font.pixelSize: BinTheme.fontSize
            color: root.active ? BinTheme.foreground : BinTheme.mutedForeground
            visible: !root.collapsed
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    // 折叠态气泡提示
    BinToolTip {
        visible: root.collapsed && root.hovered && root.label.length > 0
        text: root.label
    }
}
