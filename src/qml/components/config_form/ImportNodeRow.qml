/*
 * 导入节点行
 *
 * 一行 = 勾选框 + 名称（带公钥的加「安全」标记）+ 地址。
 *
 * 作为 ImportNodesDialog 列表的 delegate：角色由 ImportNodesViewModel 注入，
 * 勾选状态直接回写 model（setChecked），本组件不维护选中集合。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: row

    required property int index
    required property bool checked
    required property string name
    required property string uri
    required property string publicKey

    readonly property bool secured: row.publicKey !== ""

    width: ListView.view ? ListView.view.width : implicitWidth
    height: 48
    color: rowHover.hovered ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.04)
                            : "transparent"

    Behavior on color {
        ColorAnimation { duration: BinEasytierTheme.animationDuration }
    }

    HoverHandler {
        id: rowHover
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        spacing: 6

        // 勾选框：直接写回 model.checked
        BinEasytierCheckBox {
            checked: row.checked
            onCheckedChanged: ImportNodesViewModel.setChecked(row.index, checked)
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1

            BinEasytierLabel {
                Layout.fillWidth: true
                text: row.name + (row.secured ? qsTr("【安全】") : "")
                font.pixelSize: 13
                font.bold: row.secured
                elide: Text.ElideRight
            }

            BinEasytierLabel {
                Layout.fillWidth: true
                text: row.uri
                font.pixelSize: 10
                color: BinEasytierTheme.mutedForeground
                font.family: "monospace"
                elide: Text.ElideMiddle
            }
        }
    }
}
