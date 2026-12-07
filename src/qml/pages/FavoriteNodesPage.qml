/*
 * 节点收藏页
 *
 * 管理常用节点的增删改查与连通性测速。
 *
 * 两处状态需要注意：
 * - testResults 是 var 属性，QML 对其内部改写不发变更通知。任何写入都必须
 *   换成新对象整体赋值（setResult() 统一处理），否则结果文本的绑定不会刷新，
 *   表现为「点了测速但界面不动」。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Dialogs
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    color: BinEasytierTheme.background

    /* 测速结果分级用色 */
    Theme { id: appTheme }

    /* 测速结果缓存：uri → { state, ok, latency, message } */
    property var testResults: ({})

    /* ================= 测速结果 ================= */

    /*
     * 写入一条测速结果。
     * var 属性原地改写不会触发 change 通知，必须构造新对象后整体赋值。
     */
    function setResult(uri, result) {
        const next = Object.assign({}, root.testResults)
        next[uri] = result
        root.testResults = next
    }

    function resultFor(uri) {
        return root.testResults[uri]
    }

    /* 结果文案：测试中 / 延迟 / 失败原因；无结果时为空串 */
    function resultText(uri) {
        const result = root.resultFor(uri)
        if (result === undefined || result === null)
            return ""
        if (result.state === "testing")
            return qsTr("测试中…")
        if (result.ok)
            return qsTr("%1 ms").arg(result.latency)
        return qsTr("失败：%1").arg(result.message)
    }

    /* 结果着色：成功按延迟分绿/橙/红，失败为红 */
    function resultColor(uri) {
        const result = root.resultFor(uri)
        if (result === undefined || result === null)
            return "transparent"
        if (result.state === "testing")
            return BinEasytierTheme.mutedForeground
        if (!result.ok)
            return appTheme.statusRed
        if (result.latency < 60)
            return appTheme.statusGreen
        return result.latency < 200 ? appTheme.statusOrange : appTheme.statusRed
    }

    function startTest(uri) {
        root.setResult(uri, { state: "testing", ok: false, latency: 0, message: "" })
        NodeLatencyTester.testNode(uri)
    }

    function testAllNodes() {
        for (let i = 0; i < FavoriteNodeViewModel.count; ++i) {
            const uri = FavoriteNodeViewModel.uriAt(i)
            if (uri !== "")
                root.startTest(uri)
        }
    }

    /* ================= 对话框入口 ================= */

    /* 新增（id < 0）与编辑共用：字段预填转发给编辑对话框 */
    function openNodeDialog(nodeId, name, uri, publicKey) {
        nodeDialog.openFor(nodeId, name, uri, publicKey)
    }

    /* ================= 生命周期与回执 ================= */

    Component.onCompleted: FavoriteNodeViewModel.loadNodes()

    Connections {
        target: NodeLatencyTester

        function onTestFinished(uri, ok, latencyMs, message) {
            root.setResult(uri, { state: "done", ok: ok, latency: latencyMs, message: message })
        }
    }

    Connections {
        target: FavoriteNodeViewModel

        function onErrorOccurred(message) {
            AppState.showError(message)
        }
    }

    /* ================= 主体 ================= */

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: BinEasytierTheme.spaceXl
        spacing: BinEasytierTheme.spaceLg

        /* 标题行 */
        RowLayout {
            Layout.fillWidth: true
            spacing: BinEasytierTheme.spaceSm

            BinEasytierLabel {
                text: qsTr("节点收藏")
                font.pixelSize: 22
                font.bold: true
                color: BinEasytierTheme.foreground
            }

            BinEasytierLabel {
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
                text: qsTr("已收藏 %1 个节点").arg(FavoriteNodeViewModel.count)
                font.pixelSize: 12
                color: BinEasytierTheme.mutedForeground
            }

            Item { Layout.fillWidth: true }

            BinEasytierButton {
                text: qsTr("添加节点")
                onClicked: root.openNodeDialog(-1)
            }
        }

        /* 节点列表卡片 */
        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            density: "roomy"
            contentSpacing: 0

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                /* 空状态：图标 + 说明 + 主操作 */
                BinEasytierEmptyState {
                    anchors.centerIn: parent
                    visible: FavoriteNodeViewModel.count === 0
                    icon: "qrc:/icons/favorites.svg"
                    title: qsTr("还没有收藏节点")
                    hint: qsTr("收藏常用节点后，可以在创建网络时直接选用，也方便统一测速。")

                    extraContent: BinEasytierButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: BinEasytierTheme.spaceSm
                        text: qsTr("添加第一个节点")
                        onClicked: root.openNodeDialog(-1, "", "", "")
                    }
                }

                /* 节点列表：状态点 + 名称/URI + 测速结果 + 行内操作 */
                ListView {
                    id: nodeListView

                    anchors.fill: parent
                    visible: FavoriteNodeViewModel.count > 0
                    clip: true
                    spacing: BinEasytierTheme.spaceXs
                    model: FavoriteNodeViewModel

                    ScrollBar.vertical: BinEasytierScrollBar {}

                    delegate: FavoriteNodeRow {
                        resultText: root.resultText(nodeUri)
                        resultTone: root.resultColor(nodeUri)
                        testable: NodeLatencyTester.isTestable(nodeUri)

                        onTestRequested: root.startTest(nodeUri)
                        onEditRequested: root.openNodeDialog(nodeId, nodeName, nodeUri, nodePublicKey)
                        onDeleteRequested: {
                            deleteConfirmDialog.nodeName = nodeName
                            deleteConfirmDialog.nodeId = nodeId
                            deleteConfirmDialog.open()
                        }
                    }
                }
            }
        }

        /* 底部操作栏 */
        RowLayout {
            Layout.fillWidth: true
            spacing: BinEasytierTheme.spaceSm

            BinEasytierButton {
                text: qsTr("全部测速")
                variant: "outline"
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: root.testAllNodes()
            }

            BinEasytierButton {
                text: qsTr("导入节点")
                variant: "outline"
                onClicked: importModeDialog.open()
            }

            BinEasytierButton {
                text: qsTr("导出节点")
                variant: "outline"
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: exportFileDialog.open()
            }

            Item { Layout.fillWidth: true }

            BinEasytierButton {
                text: qsTr("清空列表")
                variant: "ghost"
                textColor: BinEasytierTheme.destructive
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: clearConfirmDialog.open()
            }
        }
    }

    /* ================= 对话框 ================= */

    /* 导入方式二选一 */
    BinEasytierChoiceDialog {
        id: importModeDialog

        title: qsTr("导入节点")
        stacked: true
        primaryText: qsTr("从本地文件导入")
        secondaryText: qsTr("从 URL 导入")

        onPrimaryChosen: importFileDialog.open()
        onSecondaryChosen: importUrlDialog.openAndFocus()
    }

    /* 从 URL 导入 */
    FavoriteUrlImportDialog {
        id: importUrlDialog
    }

    FileDialog {
        id: importFileDialog

        title: qsTr("导入节点")
        nameFilters: [qsTr("JSON 文件 (*.json)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.OpenFile
        onAccepted: FavoriteNodeViewModel.importNodesFromFile(selectedFile.toString())
    }

    FileDialog {
        id: exportFileDialog

        title: qsTr("导出节点")
        nameFilters: [qsTr("JSON 文件 (*.json)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.SaveFile
        currentFile: AppState.homeDirectory + "/favorite_nodes.json"

        onAccepted: {
            let target = selectedFile.toString()
            if (!target.endsWith(".json"))
                target += ".json"
            FavoriteNodeViewModel.exportNodesToFile(target)
        }
    }

    /* 新增 / 编辑节点：标题与提交目标都由 editMode 决定 */
    FavoriteNodeEditDialog {
        id: nodeDialog
    }

    /* 删除单条确认 */
    BinEasytierConfirmDialog {
        id: deleteConfirmDialog

        property string nodeName: ""
        property int nodeId: -1

        title: qsTr("确认删除")
        question: qsTr("确定要删除节点 \"%1\" 吗？").arg(deleteConfirmDialog.nodeName)

        onConfirmed: {
            if (deleteConfirmDialog.nodeId >= 0)
                FavoriteNodeViewModel.removeNode(deleteConfirmDialog.nodeId)
        }
    }

    /* 清空全部确认 */
    BinEasytierConfirmDialog {
        id: clearConfirmDialog

        title: qsTr("确认清空")
        question: qsTr("确定要清空所有节点吗？此操作不可恢复。")

        onConfirmed: FavoriteNodeViewModel.clearAll()
    }
}
