/*
 * 收藏节点行
 *
 * 一行 = 测速状态点 + 名称/地址（带公钥的加「安全」标记）+ 测速结果 + 三个行内动作。
 *
 * 作为 ListView 的 delegate：角色由 FavoriteNodeViewModel 注入。测速结果的文案与
 * 配色不在这里算——结果表归页面所有（页面要保证整表替换才发通知），
 * 本组件只接收成品的 text 与 color，因此可以脱离测速逻辑单独渲染。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: row

    required property int nodeId
    required property string nodeName
    required property string nodeUri
    required property string nodePublicKey

    /// 测速结果文案：空串表示还没测过
    property string resultText: ""
    /// 测速结果配色
    property color resultTone: BinTheme.mutedForeground
    /// 地址是否可测（未填写的地址不允许发起测速）
    property bool testable: true

    signal testRequested()
    signal editRequested()
    signal deleteRequested()

    readonly property bool hasResult: row.resultText !== ""
    readonly property bool secured: row.nodePublicKey !== ""

    width: ListView.view ? ListView.view.width : implicitWidth
    height: 58
    radius: BinTheme.radiusSm
    color: rowHover.hovered ? BinTheme.withAlpha(BinTheme.foreground, 0.05)
                            : BinTheme.withAlpha(BinTheme.foreground, 0.022)

    Behavior on color {
        ColorAnimation { duration: BinTheme.animationDuration }
    }

    HoverHandler {
        id: rowHover
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: BinTheme.spaceMd
        anchors.rightMargin: BinTheme.spaceSm
        anchors.topMargin: BinTheme.spaceSm
        anchors.bottomMargin: BinTheme.spaceSm
        spacing: BinTheme.spaceSm

        // 测速状态点：有结果为语义色，未测为弱前景色
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 7
            height: 7
            radius: 4
            color: row.hasResult ? row.resultTone
                                 : BinTheme.withAlpha(BinTheme.foreground, 0.25)
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 1

            BinLabel {
                Layout.fillWidth: true
                text: row.nodeName
                font.pixelSize: 13
                font.weight: row.secured ? Font.DemiBold : Font.Normal
                color: BinTheme.foreground
                elide: Text.ElideRight
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 5

                // 带公钥的节点标「安全」：一眼看出哪些走了公钥校验
                Rectangle {
                    width: secureText.implicitWidth + 12
                    height: 16
                    radius: 4
                    visible: row.secured
                    color: BinTheme.withAlpha(BinTheme.primary, 0.12)

                    BinLabel {
                        id: secureText
                        anchors.centerIn: parent
                        text: qsTr("安全")
                        font.pixelSize: 10
                        color: BinTheme.primary
                    }
                }

                BinLabel {
                    Layout.fillWidth: true
                    text: row.nodeUri
                    font.pixelSize: 11
                    color: BinTheme.mutedForeground
                    font.family: "monospace"
                    elide: Text.ElideMiddle
                }
            }
        }

        // 结果列固定宽度：测试中 / 延迟 / 失败原因长度不同，定宽避免行内元素左右跳
        BinLabel {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 76
            visible: row.hasResult
            text: row.resultText
            font.pixelSize: 11
            color: row.resultTone
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
        }

        BinRowAction {
            source: "qrc:/icons/test.svg"
            tooltip: qsTr("测试连通性")
            rowHovered: rowHover.hovered
            activeTint: BinTheme.foreground
            enabled: row.testable
            onClicked: row.testRequested()
        }

        BinRowAction {
            source: "qrc:/icons/edit.svg"
            tooltip: qsTr("编辑节点")
            rowHovered: rowHover.hovered
            activeTint: BinTheme.primary
            onClicked: row.editRequested()
        }

        BinRowAction {
            source: "qrc:/icons/delete.svg"
            tooltip: qsTr("删除节点")
            rowHovered: rowHover.hovered
            activeTint: BinTheme.destructive
            onClicked: row.deleteRequested()
        }
    }
}
