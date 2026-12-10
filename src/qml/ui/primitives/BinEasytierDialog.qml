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

    /* 弹窗必须显式挂到窗口 Overlay 层：默认父级是声明所在的页面（StackView 页内），
     * 弹窗打开期间页面切换/托盘触发换页时，新旧页面与弹窗同层叠画（v1.2.5「导出
     * URL 整窗内容混叠」的根因，基座注释里「挂到 Overlay」的设计意图此前未落实）。
     * v1.2.6 曾改 popupType: Popup.Window 求隔离——但应用是无边框自绘壳，独立
     * 原生窗口带来双标题，且内容底部被裁切，故回退 Item 模式，用 Overlay 父级
     * 实现「高于一切页面内容」的隔离。 */
    popupType: Popup.Item
    parent: Overlay.overlay
    margins: 16
    padding: BinEasytierTheme.cardPadding
    spacing: 0
    modal: true
    dim: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    /* 自动居中：Dialog 内置定位按打开瞬间的弹窗高度一次性计算，此后不再重算。
     * 必须让高度在 open 前就正确——默认 contentItem 是纯 Item，不聚合子项隐式
     * 尺寸，子类把布局写成 Dialog 直接子元素时弹窗高度恒为 header+padding
     * （探针实测 h=76），内容向下溢出渲染、居中残值贴底（v1.2.5「叠画」、
     * v1.2.6「双标题/裁切」的共同根因）。contentItem 聚合子项隐式尺寸后，
     * 高度随内容生长，打开即居中。覆写了 contentItem 的子类不受影响。 */
    anchors.centerIn: parent
    contentItem: Item {
        implicitWidth: childrenRect.width
        implicitHeight: childrenRect.height
    }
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
