/* @brief 从收藏导入节点对话框：展示收藏节点与公共节点，支持多选导入到当前配置的服务器列表 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/*
 * 从收藏导入节点对话框
 *
 * 数据全来自 ImportNodesViewModel（count / section / checked 角色），
 * 打开时重新加载，确定后把勾选项交给调用方。
 */
BinetDialog {
    id: root

    title: qsTr("从收藏导入节点")
    preferredWidth: 480
    standardButtons: Dialog.Ok | Dialog.Cancel

    // 对话框比通用基座高一档：列表需要竖排空间
    height: Math.min(400, parent ? parent.height - 80 : 300)

    /* 用户点击确定后发出，携带选中的节点数组 */
    signal nodesSelected(var nodes)

    /* 列表是否有数据：空态与列表的可见性都由它派生 */
    readonly property bool hasNodes: ImportNodesViewModel.count > 0

    // 每次打开时重新加载收藏和公共节点数据
    onOpened: ImportNodesViewModel.reload()

    // 确认时收集所有勾选项
    onAccepted: root.nodesSelected(ImportNodesViewModel.selectedNodes())

    contentItem: Item {
        implicitWidth: 432
        implicitHeight: 300

        ListView {
            id: listView

            anchors.fill: parent
            visible: root.hasNodes
            clip: true
            model: ImportNodesViewModel

            // 按 section 字段分组显示
            section.property: "section"
            section.criteria: ViewSection.FullString

            section.delegate: Rectangle {
                width: listView.width
                height: 32
                color: SwbTheme.secondary

                SwbLabel {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: section
                    font.bold: true
                    font.pixelSize: 13
                    color: SwbTheme.foreground
                }
            }

            delegate: Rectangle {
                id: importRow

                width: listView.width
                height: 48
                color: rowHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.04)
                     : "transparent"

                Behavior on color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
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
                    SwbCheckBox {
                        checked: model.checked
                        onCheckedChanged: ImportNodesViewModel.setChecked(index, checked)
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        SwbLabel {
                            text: model.name + (model.publicKey ? qsTr("【安全】") : "")
                            font.pixelSize: 13
                            font.bold: model.publicKey !== ""
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        SwbLabel {
                            text: model.uri
                            font.pixelSize: 10
                            color: SwbTheme.mutedForeground
                            font.family: "monospace"
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            ScrollBar.vertical: SwbScrollBar {}
        }

        // 空列表占位：与列表互斥，不必再套一层容器
        SwbLabel {
            anchors.centerIn: parent
            visible: !root.hasNodes
            text: qsTr("暂无收藏节点，请先在\"节点收藏\"页面添加")
            color: SwbTheme.mutedForeground
            font.pixelSize: 13
        }
    }
}
