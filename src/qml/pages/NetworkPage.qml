/*
 * 网络页
 *
 * 按后端连接状态分两种视图：
 *   未连接 → 一行居中提示
 *   已连接 → 总览（卡片网格）与详情（左配置列表 + 右编辑表单或运行状态）
 *
 * 详情里显示哪个配置由 NetworkPageViewModel 持有；本页只持有「在总览还是详情」
 * 这一个视图层状态，两者不互相推导，切换时不至于把已选配置连带清掉。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import BinEasyTier

Rectangle {
    id: root

    color: BinEasytierTheme.background

    // 页面初始化时查询一次运行状态，避免首帧把在跑的配置画成已停止
    Component.onCompleted: NetworkPageViewModel.refreshRunning()

    /* 未连接提示：连接过程中与彻底断开只差一行文案 */
    BinEasytierLabel {
        anchors.centerIn: parent
        visible: !BackendStatusViewModel.connected
        text: BackendStatusViewModel.connecting ? qsTr("正在连接后端...") : qsTr("后端尚未连接")
        font.pixelSize: 24
        color: BinEasytierTheme.mutedForeground
    }

    /* 已连接：总览与详情共用一个容器，切换只改 overviewMode */
    Item {
        id: connectedContent

        visible: BackendStatusViewModel.connected
        anchors.fill: parent

        /* true=总览（统计 + 卡片网格），false=详情（左列表 + 右表单/运行状态） */
        property bool overviewMode: true

        /* 选中配置并进入详情。总览的「打开」「重命名」都走这里，
         * 免得两处各写一遍「selectConfig + 切视图」 */
        function enterDetail(instanceName) {
            NetworkPageViewModel.selectConfig(instanceName)
            overviewMode = false
        }

        /* 详情右侧显示什么：没有选中项时给引导，否则按运行状态二选一 */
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
                connectedContent.enterDetail(instanceName)
            }
            onCreateRequested: {
                // 新建走向导：确认汇总一步才真正 createConfig；导入分支由向导回抛 importChosen
                newNetworkWizard.open()
            }
            onImportRequested: importChoiceDialog.open()
            onStartRequested: function(instanceName) {
                NetworkPageViewModel.startConfig(instanceName)
            }
            onStopRequested: function(instanceName) {
                NetworkPageViewModel.stopConfig(instanceName)
            }
            onRenameRequested: function(instanceName, labelText) {
                // 重命名要输入框，借左栏已有的对话框：先进详情再拉起
                connectedContent.enterDetail(instanceName)
                leftPanel.requestRename(instanceName, labelText)
            }
            onDeleteRequested: function(instanceName, labelText) {
                // 总览与详情必须一致：删除前一律经确认框（此操作不可撤销）
                overviewDeleteDialog.instanceName = instanceName
                overviewDeleteDialog.labelText = labelText
                overviewDeleteDialog.open()
            }
        }

        // ==================== 新建向导 ====================
        NewNetworkWizard {
            id: newNetworkWizard

            onImportChosen: importChoiceDialog.open()
            onCreated: function(instanceName) {
                // 创建成功后进详情视图（与旧直建流一致），错误提示由列表模型统一给出
                connectedContent.overviewMode = false
            }
        }

        // ==================== 详情视图 ====================
        RowLayout {
            anchors.fill: parent
            visible: !connectedContent.overviewMode
            spacing: 0

            InstanceList {
                id: leftPanel

                Layout.preferredWidth: 248
                Layout.fillHeight: true

                onBackRequested: connectedContent.overviewMode = true
                onConfigSelected: function(instanceName) {
                    NetworkPageViewModel.selectConfig(instanceName)
                }
                onCreateRequested: NetworkPageViewModel.createConfig()
                onDeleteRequested: function(instanceName) {
                    NetworkPageViewModel.deleteConfig(instanceName)
                }
                onRenameRequested: function(instanceName, newDisplayName) {
                    NetworkPageViewModel.renameConfig(instanceName, newDisplayName)
                }
                onStartRequested: function(instanceName) {
                    NetworkPageViewModel.startConfig(instanceName)
                }
                onStopRequested: function(instanceName) {
                    NetworkPageViewModel.stopConfig(instanceName)
                }
                onImportRequested: importChoiceDialog.open()
            }

            // 右侧内容区：卡片化容器，与总览页的卡片语言保持一致
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: BinEasytierTheme.spaceLg
                radius: BinEasytierTheme.radius
                color: BinEasytierTheme.popover
                border.width: 1
                border.color: BinEasytierTheme.border

                Loader {
                    id: contentLoader

                    anchors.fill: parent
                    anchors.margins: 1
                    sourceComponent: connectedContent.contentComponent()
                }
            }
        }

        // ==================== 内容区组件 ====================
        Component {
            id: emptyContentComponent

            Item {
                anchors.fill: parent

                BinEasytierEmptyState {
                    anchors.centerIn: parent
                    // 用 qrc 内已有的网络页图标；home.svg 未在 resources.qrc 中注册
                    icon: "qrc:/icons/net-page.svg"
                    title: qsTr("请先选中或新建配置项")
                    hint: qsTr("选中左侧配置查看详情，运行后此处展示网络状态")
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

        // ==================== 导入 ====================
        // 两个来源（本地文件 / 网络链接）先选其一，再进各自的输入方式
        BinEasytierChoiceDialog {
            id: importChoiceDialog

            title: qsTr("导入配置")
            primaryText: qsTr("从文件导入")
            secondaryText: qsTr("从 URL 导入")

            onPrimaryChosen: importFileDialog.open()
            onSecondaryChosen: importUrlDialog.open()
        }

        ConfigUrlImportDialog {
            id: importUrlDialog
        }

        FileDialog {
            id: importFileDialog

            title: qsTr("导入配置")
            nameFilters: [qsTr("TOML 文件 (*.toml)"), qsTr("所有文件 (*)")]
            fileMode: FileDialog.OpenFile
            onAccepted: NetworkPageViewModel.importConfigFile(selectedFile.toString())
        }

        // 导入失败的原因由列表模型统一给出，页面只负责弹窗
        Connections {
            target: ConfigListModel
            function onImportFailed(message) { AppState.showError(message) }
        }

        // 删除确认：总览卡片右键与详情左栏共用（详情左栏另有自己的确认框，
        // 这里只服务总览路径，保证「删除不可撤销」在所有入口前都有一次确认）
        BinEasytierConfirmDialog {
            id: overviewDeleteDialog

            property string instanceName: ""
            property string labelText: ""

            title: qsTr("删除配置")
            question: qsTr("确定要删除配置「%1」吗？此操作不可撤销。").arg(overviewDeleteDialog.labelText)

            onConfirmed: {
                if (overviewDeleteDialog.instanceName !== "")
                    NetworkPageViewModel.deleteConfig(overviewDeleteDialog.instanceName)
                overviewDeleteDialog.instanceName = ""
            }
            onRejected: overviewDeleteDialog.instanceName = ""
        }
    }
}
