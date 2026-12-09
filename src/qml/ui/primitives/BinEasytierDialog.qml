/*
 * 对话框基座（v2）
 *
 * 结构复刻上游 SwbDialog（该结构在本项目测试与运行环境验证过无绑定环），
 * 换 BinEasytierTheme v2 token 与 v2 视觉； BinEasytierDialog 的 API（preferredWidth /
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

    /* Popup.Item 会把弹窗嵌入声明处页面：页面切换时旧页面与弹窗内容同层叠画
     * （导出 URL 时整窗内容混叠的实际 bug 来源）。Window 模式在桌面端落独立
     * 弹窗窗口，与页面内容物理隔离，杜绝跨页叠画。 */
    popupType: Popup.Window
    margins: 16
    padding: BinEasytierTheme.cardPadding
    spacing: 0
    modal: true
    dim: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    anchors.centerIn: parent
    width: Math.min(root.preferredWidth, parent ? parent.width - root.edgeGap : root.preferredWidth)

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: BinEasytierTheme.durationFast; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 0.95; to: 1.0; duration: BinEasytierTheme.durationFast; easing.type: Easing.OutCubic }
    }

    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: BinEasytierTheme.durationFast; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 1.0; to: 0.95; duration: BinEasytierTheme.durationFast; easing.type: Easing.OutCubic }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            radius: BinEasytierTheme.radiusLg
            color: BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.1)
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.max(0, BinEasytierTheme.radiusLg - 1)
            color: BinEasytierTheme.popover
        }
    }

    header: Item {
        implicitHeight: visible ? 44 : 0
        visible: root.title.length > 0

        BinEasytierLabel {
            anchors.left: parent.left
            anchors.right: closeButton.left
            anchors.leftMargin: 16
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            font.pixelSize: BinEasytierTheme.fontH2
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
                font.pixelSize: BinEasytierTheme.fontH2
                color: closeButton.hovered ? BinEasytierTheme.foreground : BinEasytierTheme.mutedForeground
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                renderType: Text.NativeRendering
            }

            background: Rectangle {
                radius: BinEasytierTheme.radiusSm
                color: closeButton.hovered ? BinEasytierTheme.surfaceHover : "transparent"
            }

            onClicked: root.reject()
        }
    }

    /* 底部按钮区：Basic 默认按钮/底色（palette.window 深色条）与浅色卡片撞色，
     * 统一走 BinEasytierButton：肯定类（OK/Yes/Apply）主色实底，否定类描边样式，
     * 标准按钮文案按当前语言映射（应用未加载 qtbase 翻译，OK/Cancel 会落英文）。 */
    footer: DialogButtonBox {
        id: buttonBox

        visible: count > 0
        spacing: BinEasytierTheme.spaceSm
        padding: 0
        topPadding: BinEasytierTheme.spaceMd
        /* 必须显式右对齐：undefined 时按钮会被均分拉伸占满整行并溢出卡片内边距 */
        alignment: Qt.AlignRight

        background: null

        function retranslateButtons() {
            const map = {}
            map[DialogButtonBox.Ok] = qsTr("确定")
            map[DialogButtonBox.Cancel] = qsTr("取消")
            map[DialogButtonBox.Yes] = qsTr("是")
            map[DialogButtonBox.No] = qsTr("否")
            map[DialogButtonBox.Close] = qsTr("关闭")
            map[DialogButtonBox.Apply] = qsTr("应用")
            map[DialogButtonBox.Save] = qsTr("保存")
            map[DialogButtonBox.Discard] = qsTr("放弃")
            for (const sb in map) {
                const button = standardButton(sb)
                if (button)
                    button.text = map[sb]
            }
        }

        Component.onCompleted: buttonBox.retranslateButtons()

        delegate: BinEasytierButton {
            // 注意：role 是顺序枚举值而非位标志，按位与不可靠，必须等值判断
            readonly property int role: DialogButtonBox.buttonRole
            readonly property bool affirmative:
                role === DialogButtonBox.AcceptRole
                || role === DialogButtonBox.YesRole
                || role === DialogButtonBox.ApplyRole

            variant: affirmative ? "solid" : "outline"
        }
    }

    T.Overlay.modal: Rectangle {
        color: BinEasytierTheme.withAlpha("#000000", 0.12)
    }

    T.Overlay.modeless: Rectangle {
        color: "transparent"
    }
}
