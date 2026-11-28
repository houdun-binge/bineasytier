/* @brief 网络页面：配置管理与网络运行的入口页面，根据后端连接状态切换显示连接提示或完整功能面板，Swb 控件迁移版 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import BinEasyTier
import SwbControls

// 网络页面：配置管理与网络运行的入口页面
// 根据后端连接状态显示不同视图：
//   未连接 → 连接提示
//   已连接 → 左侧配置列表 + 右侧配置编辑或运行状态
/* @brief 网络页面根容器，管理左侧面板和右侧内容区的布局 */
Rectangle {
    id: root

    color: SwbTheme.background

    // 页面初始化时查询运行状态
    Component.onCompleted: NetworkPageViewModel.refreshRunning()

    // 未连接状态：显示连接提示
    Item {
        visible: !BackendStatusViewModel.connected
        anchors.fill: parent

        SwbLabel {
            anchors.centerIn: parent
            text: BackendStatusViewModel.connecting
                ? qsTr("正在连接后端...")
                : qsTr("后端尚未连接")
            font.pixelSize: 24
            color: SwbTheme.mutedForeground
        }
    }

    // 已连接状态：显示完整功能面板
    Item {
        id: connectedContent

        visible: BackendStatusViewModel.connected
        anchors.fill: parent

        /* 视图层：true=总览（统计 + 卡片网格），false=详情（左列表 + 右表单/运行状态） */
        property bool overviewMode: true

        function contentComponent() {
            if (NetworkPageViewModel.currentInstanceName === "")
                return emptyContentComponent
            if (NetworkPageViewModel.showEditor)
                return networkOptionsComponent
            if (NetworkPageViewModel.showRuntimeStatus)
                return networkRuntimeStatusComponent
            return emptyContentComponent
        }

        // ==================== 总览视图 ====================
        NetworkOverview {
            anchors.fill: parent
            visible: connectedContent.overviewMode

            onOpenConfigRequested: function(instanceName) {
                NetworkPageViewModel.selectConfig(instanceName)
                connectedContent.overviewMode = false
            }
            onCreateRequested: {
                const name = NetworkPageViewModel.createConfig()
                if (name !== "")
                    connectedContent.overviewMode = false
            }
            onImportRequested: importChoiceDialog.open()
            onStartRequested: function(instanceName) {
                NetworkPageViewModel.startConfig(instanceName)
            }
            onStopRequested: function(instanceName) {
                NetworkPageViewModel.stopConfig(instanceName)
            }
            onRenameRequested: function(instanceName, labelText) {
                // 重命名需要输入框，交回实例列表的对话框流程
                NetworkPageViewModel.selectConfig(instanceName)
                connectedContent.overviewMode = false
                leftPanel.requestRename(instanceName, labelText)
            }
            onDeleteRequested: function(instanceName) {
                NetworkPageViewModel.deleteConfig(instanceName)
            }
        }

        Component {
            id: emptyContentComponent

            Item {
                anchors.fill: parent

                // 空态引导：图标占位 + 说明 + 主操作按钮，替代单行灰字提示
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: SwbTheme.spaceLg

                    Rectangle {
                        width: 56
                        height: 56
                        radius: 16
                        color: SwbTheme.popover
                        border.width: 1
                        border.color: SwbTheme.border
                        Layout.alignment: Qt.AlignHCenter

                        SwbLabel {
                            anchors.centerIn: parent
                            text: qsTr("⌂")
                            font.pixelSize: 26
                            color: SwbTheme.mutedForeground
                        }
                    }

                    SwbLabel {
                        text: qsTr("请先选中或新建配置项")
                        font.pixelSize: 18
                        color: SwbTheme.mutedForeground
                        Layout.alignment: Qt.AlignHCenter
                    }

                    SwbLabel {
                        text: qsTr("选中左侧配置查看详情，运行后此处展示网络状态")
                        font: FontHelper.smallFont
                        color: SwbTheme.mutedForeground
                        Layout.alignment: Qt.AlignHCenter
                    }
                }
            }
        }

        Component {
            id: networkOptionsComponent

            NetworkOptions {
                anchors.fill: parent
            }
        }

        Component {
            id: networkRuntimeStatusComponent

            NetworkRuningStatus {
                anchors.fill: parent
            }
        }

        RowLayout {
            anchors.fill: parent
            visible: !connectedContent.overviewMode
            spacing: 0

            // 左侧面板：配置列表
            InstanceList {
                id: leftPanel
                Layout.preferredWidth: 248
                Layout.fillHeight: true
                onBackRequested: connectedContent.overviewMode = true
                onConfigSelected: function(instanceName) { NetworkPageViewModel.selectConfig(instanceName) }
                onCreateRequested: NetworkPageViewModel.createConfig()
                onDeleteRequested: function(instanceName) { NetworkPageViewModel.deleteConfig(instanceName) }
                onRenameRequested: function(instanceName, newDisplayName) {
                    NetworkPageViewModel.renameConfig(instanceName, newDisplayName)
                }
                onStartRequested: function(instanceName) { NetworkPageViewModel.startConfig(instanceName) }
                onStopRequested: function(instanceName) { NetworkPageViewModel.stopConfig(instanceName) }
                onImportRequested: importChoiceDialog.open()
            }

            // 右侧内容区：卡片化容器，与总览页的卡片语言保持一致
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    id: contentCard

                    anchors.fill: parent
                    anchors.margins: SwbTheme.spaceLg
                    radius: SwbTheme.radius
                    color: SwbTheme.popover
                    border.width: 1
                    border.color: SwbTheme.border

                    // 右侧内容区：根据状态切换显示（编辑表单 / 运行状态）
                    Loader {
                        id: contentLoader
                        anchors.fill: parent
                        anchors.margins: 1
                        sourceComponent: connectedContent.contentComponent()
                    }
                }
            }
        }

        // 导入方式选择对话框
        SwbDialog {
            id: importChoiceDialog
            title: qsTr("导入配置")
            parent: Overlay.overlay
            anchors.centerIn: parent
            standardButtons: Dialog.Cancel
            RowLayout {
                spacing: 12
                SwbButton {
                    text: qsTr("从文件导入")
                    Layout.fillWidth: true
                    onClicked: {
                        importChoiceDialog.close()
                        importFileDialog.open()
                    }
                }
                SwbButton {
                    variant: "outline"
                    text: qsTr("从 URL 导入")
                    Layout.fillWidth: true
                    onClicked: {
                        importChoiceDialog.close()
                        importUrlDialog.open()
                    }
                }
            }
        }

        // 导入 URL 对话框
        SwbDialog {
            id: importUrlDialog
            title: qsTr("从 URL 导入")
            parent: Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(520, parent ? parent.width - 48 : 480)
            standardButtons: Dialog.Ok | Dialog.Cancel
            ColumnLayout {
                width: parent ? parent.width : 480
                spacing: 8
                SwbLabel { text: qsTr("粘贴 bin:// 开头的配置 URL：") }
                SwbScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 80

                    SwbTextArea {
                        id: importUrlField
                        placeholderText: "bin://..."
                        wrapMode: TextEdit.WrapAnywhere
                    }
                }
            }
            onAccepted: {
                NetworkPageViewModel.importConfigUrl(importUrlField.text)
                importUrlField.text = ""
            }
        }

        // 导入配置文件对话框
        FileDialog {
            id: importFileDialog
            title: qsTr("导入配置")
            nameFilters: [qsTr("TOML 文件 (*.toml)"), qsTr("所有文件 (*)")]
            fileMode: FileDialog.OpenFile
            onAccepted: {
                NetworkPageViewModel.importConfigFile(selectedFile.toString())
            }
        }

        // 导入失败时的错误提示
        Connections {
            target: ConfigListModel
            function onImportFailed(message) { AppState.showError(message) }
        }
    }
}
