/*
 * 对话框基座（v2）
 *
 * 结构复刻上游 SwbDialog（该结构在本项目测试与运行环境验证过无绑定环），
 * 换 BinetTheme v2 token 与 v2 视觉； BinetDialog 的 API（preferredWidth /
 * edgeGap / 居中收窄）保持不变，使用方无需改动。
 *
 * 统一三件在项目里反复出现的事：挂到 Overlay、居中、宽度按窗口收敛。
 */
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import BinEasyTier

Dialog {
    id: root

    /* 理想宽度，窗口过窄时按窗口宽度收敛 */
    property int preferredWidth: 520

    /* 与窗口边缘保留的最小间隙 */
    readonly property int edgeGap: 48

    popupType: Popup.Item
    margins: 16
    padding: BinetTheme.cardPadding
    spacing: 0
    modal: true
    dim: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    anchors.centerIn: parent
    width: Math.min(root.preferredWidth, parent ? parent.width - root.edgeGap : root.preferredWidth)

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: BinetTheme.durationFast; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 0.95; to: 1.0; duration: BinetTheme.durationFast; easing.type: Easing.OutCubic }
    }

    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: BinetTheme.durationFast; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 1.0; to: 0.95; duration: BinetTheme.durationFast; easing.type: Easing.OutCubic }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            radius: BinetTheme.radiusLg
            color: BinetTheme.withAlpha(BinetTheme.foreground, 0.1)
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.max(0, BinetTheme.radiusLg - 1)
            color: BinetTheme.popover
        }
    }

    header: Item {
        implicitHeight: visible ? 44 : 0
        visible: root.title.length > 0

        BinetLabel {
            anchors.left: parent.left
            anchors.right: closeButton.left
            anchors.leftMargin: 16
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            font.pixelSize: BinetTheme.fontH2
            elide: Text.ElideRight
        }

        AbstractButton {
            id: closeButton

            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 28
            hoverEnabled: true
            Accessible.name: qsTr("关闭")

            contentItem: Text {
                text: "×"
                font.pixelSize: BinetTheme.fontH2
                color: closeButton.hovered ? BinetTheme.foreground : BinetTheme.mutedForeground
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                renderType: Text.NativeRendering
            }

            background: Rectangle {
                radius: BinetTheme.radiusSm
                color: closeButton.hovered ? BinetTheme.surfaceHover : "transparent"
            }

            onClicked: root.reject()
        }
    }

    footer: DialogButtonBox {
        visible: count > 0
    }

    T.Overlay.modal: Rectangle {
        color: BinetTheme.withAlpha("#000000", 0.12)
    }

    T.Overlay.modeless: Rectangle {
        color: "transparent"
    }
}
