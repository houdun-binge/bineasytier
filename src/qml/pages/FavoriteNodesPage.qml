/* @brief 节点收藏页面：管理常用节点的增删改查，支持节点名称/URI/公钥的编辑和清空操作，Swb 控件迁移页 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Dialogs
import QtQuick.Layouts
import BinEasyTier
import SwbControls

// 节点收藏页面：管理常用节点的增删改查
/* @brief 收藏页面根容器，包含节点列表和添加/清空按钮 */
Rectangle {
    id: root

    color: SwbTheme.background

    // 状态色常量（连通性测试结果着色用）
    Theme { id: appTheme }

    /* 当前正在编辑的节点数据库 ID，-1 表示新增模式 */
    property int editNodeId: -1
    /* 是否为编辑模式：true=编辑已有节点，false=新增节点 */
    property bool editMode: false

    /* 连通性测试结果缓存：uri → { ok, latency, message } */
    property var testResults: ({})

    /* 根据测试结果返回状态文本与颜色 */
    function resultText(uri) {
        var r = testResults[uri]
        if (r === undefined || r === null)
            return ""
        if (r.state === "testing")
            return qsTr("测试中…")
        if (r.ok)
            return qsTr("%1 ms").arg(r.latency)
        return qsTr("失败：%1").arg(r.message)
    }

    function resultColor(uri) {
        var r = testResults[uri]
        if (r === undefined || r === null)
            return "transparent"
        if (r.state === "testing")
            return SwbTheme.mutedForeground
        if (r.ok)
            return r.latency < 60 ? appTheme.statusGreen
                 : r.latency < 200 ? appTheme.statusOrange
                 : appTheme.statusRed
        return appTheme.statusRed
    }

    /* 对指定 URI 发起连通性测试 */
    function startTest(uri) {
        // 必须以新对象整体赋值：原地改写后回赋同一引用不会触发 var 属性 change 通知，
        // 依赖 testResults 的结果文本绑定将永不刷新（测速结果不显示的根因）
        testResults = Object.assign({}, testResults)
        testResults[uri] = { state: "testing", ok: false, latency: 0, message: "" }
        testResults = Object.assign({}, testResults)
        NodeLatencyTester.testNode(uri)
    }

    /* 对全部收藏节点发起连通性测试 */
    function testAllNodes() {
        for (var i = 0; i < FavoriteNodeViewModel.count; ++i) {
            var uri = FavoriteNodeViewModel.uriAt(i)
            if (uri !== "")
                startTest(uri)
        }
    }

    // 页面加载时从数据库读取节点列表
    Component.onCompleted: FavoriteNodeViewModel.loadNodes()

    // 监听连通性测试结果信号，写入缓存驱动 UI 刷新
    Connections {
        target: NodeLatencyTester
        function onTestFinished(uri, ok, latencyMs, message) {
            // 以新对象整体赋值触发绑定刷新（同引用回赋不发射 change 通知）
            var map = Object.assign({}, testResults)
            map[uri] = { state: "done", ok: ok, latency: latencyMs, message: message }
            testResults = map
        }
    }

    // 监听 ViewModel 错误信号，转发到全局错误提示
    Connections {
        target: FavoriteNodeViewModel
        function onErrorOccurred(message) { AppState.showError(message) }
    }

    // 打开新增节点对话框：清空编辑字段并进入新增模式
    function openAddDialog() {
        editNameField.text = ""
        editUriField.text = ""
        editPublicKeyField.text = ""
        editNodeId = -1
        editMode = false
        nodeDialog.open()
    }

    // 打开编辑节点对话框：带入当前行数据
    function openEditDialog(id, name, uri, publicKey) {
        editNameField.text = name
        editUriField.text = uri
        editPublicKeyField.text = publicKey
        editNodeId = id
        editMode = true
        nodeDialog.open()
    }

    // 主布局：标题行 + 节点卡片 + 底部操作栏，与日志页/设置页共用同一套卡片节奏
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SwbTheme.spaceXl
        spacing: SwbTheme.spaceLg

        // ==================== 标题行 ====================
        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                text: qsTr("节点收藏")
                font.pixelSize: 22
                font.bold: true
                color: SwbTheme.foreground
            }

            SwbLabel {
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
                text: qsTr("已收藏 %1 个节点").arg(FavoriteNodeViewModel.count)
                font.pixelSize: 12
                color: SwbTheme.mutedForeground
            }

            Item { Layout.fillWidth: true }

            SwbButton {
                text: qsTr("添加节点")
                onClicked: root.openAddDialog()
            }
        }

        // ==================== 节点列表 ====================
        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            density: "roomy"
            contentSpacing: 0

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // 空状态：图标 + 说明 + 主操作，替代单行灰字
                ColumnLayout {
                    visible: FavoriteNodeViewModel.count === 0
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 360)
                    spacing: SwbTheme.spaceSm

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 52
                        height: 52
                        radius: 16
                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.10)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/favorites.svg"
                            color: SwbTheme.primary
                            sourceSize.width: 22
                            sourceSize.height: 22
                            width: 22
                            height: 22
                            fillMode: Image.PreserveAspectFit
                        }
                    }

                    Item { Layout.preferredHeight: 2 }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("还没有收藏节点")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                        horizontalAlignment: Text.AlignHCenter
                    }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("收藏常用节点后，可以在创建网络时直接选用，也方便统一测速。")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }

                    SwbButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: SwbTheme.spaceSm
                        text: qsTr("添加第一个节点")
                        onClicked: root.openAddDialog()
                    }
                }

                // 节点列表：紧凑行（状态点 + 名称/URI + 测速结果 + 行内操作）
                ListView {
                    id: nodeListView
                    visible: FavoriteNodeViewModel.count > 0
                    anchors.fill: parent
                    clip: true
                    spacing: SwbTheme.spaceXs
                    model: FavoriteNodeViewModel

                    ScrollBar.vertical: SwbScrollBar {}

                    delegate: Rectangle {
                        id: nodeRow

                        required property int nodeId
                        required property string nodeName
                        required property string nodeUri
                        required property string nodePublicKey

                        /* 是否已有测速结果（测试中/成功/失败都算） */
                        readonly property bool hasResult: root.resultText(nodeUri) !== ""
                        /* 测速结果的语义色：成功按延迟分级，失败为红 */
                        readonly property color resultTone: root.resultColor(nodeUri)

                        width: nodeListView.width
                        height: 58
                        radius: SwbTheme.radiusSm
                        color: rowHover.hovered
                               ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                               : SwbTheme.withAlpha(SwbTheme.foreground, 0.022)

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        HoverHandler {
                            id: rowHover
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 8
                            anchors.topMargin: 8
                            anchors.bottomMargin: 8
                            spacing: SwbTheme.spaceSm

                            // 测速状态点：有结果时按延迟着色，未测为弱前景色
                            Rectangle {
                                Layout.alignment: Qt.AlignVCenter
                                width: 7
                                height: 7
                                radius: 4
                                color: nodeRow.hasResult
                                       ? nodeRow.resultTone
                                       : SwbTheme.withAlpha(SwbTheme.foreground, 0.25)
                            }

                            // 名称 + URI（公钥节点在副行前置「安全」标记）
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 1

                                SwbLabel {
                                    Layout.fillWidth: true
                                    text: nodeRow.nodeName
                                    font.pixelSize: 13
                                    font.weight: nodeRow.nodePublicKey !== "" ? Font.DemiBold : Font.Normal
                                    color: SwbTheme.foreground
                                    elide: Text.ElideRight
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 5

                                    // 公钥校验标记：浅主色底的极小标签
                                    Rectangle {
                                        visible: nodeRow.nodePublicKey !== ""
                                        height: 16
                                        width: secureText.implicitWidth + 12
                                        radius: 4
                                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.12)

                                        SwbLabel {
                                            id: secureText
                                            anchors.centerIn: parent
                                            text: qsTr("安全")
                                            font.pixelSize: 10
                                            color: SwbTheme.primary
                                        }
                                    }

                                    SwbLabel {
                                        Layout.fillWidth: true
                                        text: nodeRow.nodeUri
                                        font.pixelSize: 11
                                        color: SwbTheme.mutedForeground
                                        font.family: "monospace"
                                        elide: Text.ElideMiddle
                                    }
                                }
                            }

                            // 测速结果：测试中 / 延迟 / 失败原因
                            SwbLabel {
                                Layout.alignment: Qt.AlignVCenter
                                Layout.preferredWidth: 76
                                visible: nodeRow.hasResult
                                text: root.resultText(nodeRow.nodeUri)
                                font.pixelSize: 11
                                color: nodeRow.resultTone
                                horizontalAlignment: Text.AlignRight
                                elide: Text.ElideRight
                            }

                            // 行内操作：静息半透明、悬浮加深，避免常驻高对比图标抢视线
                            IconToolButton {
                                iconSource: "qrc:/icons/test.svg"
                                iconTint: rowHover.hovered ? SwbTheme.foreground
                                                           : SwbTheme.mutedForeground
                                flat: true
                                opacity: rowHover.hovered ? 1.0 : 0.6
                                enabled: NodeLatencyTester.isTestable(nodeRow.nodeUri)
                                onClicked: root.startTest(nodeRow.nodeUri)

                                Behavior on opacity {
                                    NumberAnimation { duration: SwbTheme.animationDuration }
                                }

                                SwbToolTip {
                                    text: qsTr("测试连通性")
                                    visible: parent.hovered
                                }
                            }

                            IconToolButton {
                                iconSource: "qrc:/icons/edit.svg"
                                iconTint: rowHover.hovered ? SwbTheme.primary
                                                           : SwbTheme.mutedForeground
                                flat: true
                                opacity: rowHover.hovered ? 1.0 : 0.6
                                onClicked: root.openEditDialog(nodeRow.nodeId,
                                                               nodeRow.nodeName,
                                                               nodeRow.nodeUri,
                                                               nodeRow.nodePublicKey)

                                Behavior on opacity {
                                    NumberAnimation { duration: SwbTheme.animationDuration }
                                }

                                SwbToolTip {
                                    text: qsTr("编辑节点")
                                    visible: parent.hovered
                                }
                            }

                            IconToolButton {
                                iconSource: "qrc:/icons/delete.svg"
                                iconTint: rowHover.hovered ? SwbTheme.destructive
                                                           : SwbTheme.mutedForeground
                                flat: true
                                opacity: rowHover.hovered ? 1.0 : 0.6
                                onClicked: {
                                    deleteConfirmDialog.nodeName = nodeRow.nodeName
                                    deleteConfirmDialog.nodeId = nodeRow.nodeId
                                    deleteConfirmDialog.open()
                                }

                                Behavior on opacity {
                                    NumberAnimation { duration: SwbTheme.animationDuration }
                                }

                                SwbToolTip {
                                    text: qsTr("删除节点")
                                    visible: parent.hovered
                                }
                            }
                        }
                    }
                }
            }
        }

        // ==================== 底部操作栏 ====================
        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbButton {
                text: qsTr("全部测速")
                variant: "outline"
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: root.testAllNodes()
            }

            SwbButton {
                text: qsTr("导入节点")
                variant: "outline"
                onClicked: importModeDialog.open()
            }

            SwbButton {
                text: qsTr("导出节点")
                variant: "outline"
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: exportNodesFileDialog.open()
            }

            Item { Layout.fillWidth: true }

            SwbButton {
                text: qsTr("清空列表")
                variant: "ghost"
                textColor: SwbTheme.destructive
                enabled: FavoriteNodeViewModel.count > 0
                onClicked: clearConfirmDialog.open()
            }
        }
    }

    // 批量导入方式选择对话框
    SwbDialog {
        id: importModeDialog
        title: qsTr("导入节点")
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 48 : 320)

        ColumnLayout {
            width: parent ? parent.width : 320
            spacing: 8

            SwbButton {
                Layout.fillWidth: true
                text: qsTr("从本地文件导入")
                onClicked: {
                    importModeDialog.close()
                    importNodesFileDialog.open()
                }
            }

            SwbButton {
                Layout.fillWidth: true
                text: qsTr("从 URL 导入")
                variant: "outline"
                onClicked: {
                    importModeDialog.close()
                    importUrlField.text = ""
                    importUrlDialog.open()
                }
            }
        }
    }

    // 批量导入 URL 输入对话框
    SwbDialog {
        id: importUrlDialog
        title: qsTr("从 URL 导入节点")
        standardButtons: Dialog.Ok | Dialog.Cancel
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, parent ? parent.width - 48 : 360)

        ColumnLayout {
            width: parent ? parent.width : 360
            spacing: 8

            SwbLabel {
                text: qsTr("节点 JSON 地址（http/https）")
            }

            SwbTextField {
                id: importUrlField
                Layout.fillWidth: true
                placeholderText: qsTr("https://example.com/nodes.json")
                inputMethodHints: Qt.ImhUrlCharactersOnly
            }
        }

        onOpened: importUrlField.forceActiveFocus()
        onAccepted: {
            var url = importUrlField.text.trim()
            if (url)
                FavoriteNodeViewModel.importNodesFromUrl(url)
        }
    }

    // 批量导入收藏节点文件对话框
    FileDialog {
        id: importNodesFileDialog
        title: qsTr("导入节点")
        nameFilters: [qsTr("JSON 文件 (*.json)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.OpenFile
        onAccepted: FavoriteNodeViewModel.importNodesFromFile(selectedFile.toString())
    }

    // 批量导出收藏节点文件对话框
    FileDialog {
        id: exportNodesFileDialog
        title: qsTr("导出节点")
        nameFilters: [qsTr("JSON 文件 (*.json)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.SaveFile
        currentFile: AppState.homeDirectory + "/favorite_nodes.json"
        onAccepted: {
            var url = selectedFile.toString()
            if (!url.endsWith(".json"))
                url += ".json"
            FavoriteNodeViewModel.exportNodesToFile(url)
        }
    }

    // 节点编辑/添加对话框
    SwbDialog {
        id: nodeDialog
        title: editMode ? qsTr("编辑节点") : qsTr("添加节点")
        standardButtons: Dialog.Ok | Dialog.Cancel
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, parent ? parent.width - 48 : 360)

        ColumnLayout {
            width: parent ? parent.width : 360
            spacing: 8

            SwbLabel {
                text: qsTr("节点名称（必填）")
            }

            SwbTextField {
                id: editNameField
                Layout.fillWidth: true
                placeholderText: qsTr("请输入节点名称")
            }

            SwbLabel {
                text: qsTr("节点地址（必填）")
            }

            SwbTextField {
                id: editUriField
                Layout.fillWidth: true
                placeholderText: qsTr("例如：tcp://example.com:27773")
            }

            SwbLabel {
                text: qsTr("节点公钥（选填）")
            }

            SwbTextField {
                id: editPublicKeyField
                Layout.fillWidth: true
                placeholderText: qsTr("留空表示不使用公钥验证")
            }
        }

        // 对话框打开后自动聚焦名称输入框
        onOpened: {
            editNameField.forceActiveFocus()
        }

        // 点击确定：校验必填字段后保存
        onAccepted: {
            var name = editNameField.text.trim()
            var uri = editUriField.text.trim()
            var publicKey = editPublicKeyField.text.trim()

            if (!name || !uri) return

            if (editMode && editNodeId >= 0) {
                FavoriteNodeViewModel.updateNode(editNodeId, name, uri, publicKey)
            } else {
                FavoriteNodeViewModel.addNode(name, uri, publicKey)
            }
        }
    }

    // 删除单个节点确认对话框
    SwbDialog {
        id: deleteConfirmDialog
        title: qsTr("确认删除")
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(320, parent.width - 32)
        standardButtons: Dialog.Yes | Dialog.No

        property string nodeName: ""
        property int nodeId: -1

        SwbLabel {
            text: qsTr("确定要删除节点 \"%1\" 吗？").arg(deleteConfirmDialog.nodeName)
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 280
        }

        onAccepted: {
            if (deleteConfirmDialog.nodeId >= 0)
                FavoriteNodeViewModel.removeNode(deleteConfirmDialog.nodeId)
        }
    }

    // 清空全部节点确认对话框
    SwbDialog {
        id: clearConfirmDialog
        title: qsTr("确认清空")
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(320, parent.width - 32)
        standardButtons: Dialog.Yes | Dialog.No

        SwbLabel {
            text: qsTr("确定要清空所有节点吗？此操作不可恢复。")
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 280
        }

        onAccepted: FavoriteNodeViewModel.clearAll()
    }
}
