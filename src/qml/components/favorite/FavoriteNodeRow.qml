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
    property color resultTone: BinEasytierTheme.mutedForeground
    /// 地址是否可测（未填写的地址不允许发起测速）
    property bool testable: true

    signal testRequested()
    signal editRequested()
    signal deleteRequested()

    readonly property bool hasResult: row.resultText !== ""
    readonly property bool secured: row.nodePublicKey !== ""

    width: ListView.view ? ListView.view.width : implicitWidth
    height: 58
    radius: BinEasytierTheme.radiusSm
    color: rowHover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.05)
                            : BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.022)

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    HoverHandler {
        id: rowHover
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: BinEasytierTheme.spaceMd
        anchors.rightMargin: BinEasytierTheme.spaceSm
        anchors.topMargin: BinEasytierTheme.spaceSm
        anchors.bottomMargin: BinEasytierTheme.spaceSm
        spacing: BinEasytierTheme.spaceSm

        // 测速状态点：有结果为语义色，未测为弱前景色
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 7
            height: 7
            radius: 4
            color: row.hasResult ? row.resultTone
                                 : BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.25)
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 1

            BinEasytierLabel {
                Layout.fillWidth: true
                text: row.nodeName
                font.pixelSize: 13
                font.weight: row.secured ? Font.DemiBold : Font.Normal
                color: BinEasytierTheme.foreground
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
                    color: BinEasytierTheme.withAlpha(BinEasytierTheme.primary, 0.12)

                    BinEasytierLabel {
                        id: secureText
                        anchors.centerIn: parent
                        text: qsTr("安全")
                        font.pixelSize: 10
                        color: BinEasytierTheme.primary
                    }
                }

                BinEasytierLabel {
                    Layout.fillWidth: true
                    text: row.nodeUri
                    font.pixelSize: 11
                    color: BinEasytierTheme.mutedForeground
                    font.family: "monospace"
                    elide: Text.ElideMiddle
                }
            }
        }

        // 结果列固定宽度：测试中 / 延迟 / 失败原因长度不同，定宽避免行内元素左右跳
        BinEasytierLabel {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 76
            visible: row.hasResult
            text: row.resultText
            font.pixelSize: 11
            color: row.resultTone
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
        }

        BinEasytierRowAction {
            source: "qrc:/icons/test.svg"
            tooltip: qsTr("测试连通性")
            rowHovered: rowHover.hovered
            activeTint: BinEasytierTheme.foreground
            enabled: row.testable
            onClicked: row.testRequested()
        }

        BinEasytierRowAction {
            source: "qrc:/icons/edit.svg"
            tooltip: qsTr("编辑节点")
            rowHovered: rowHover.hovered
            activeTint: BinEasytierTheme.primary
            onClicked: row.editRequested()
        }

        BinEasytierRowAction {
            source: "qrc:/icons/delete.svg"
            tooltip: qsTr("删除节点")
            rowHovered: rowHover.hovered
            activeTint: BinEasytierTheme.destructive
            onClicked: row.deleteRequested()
        }
    }
}
