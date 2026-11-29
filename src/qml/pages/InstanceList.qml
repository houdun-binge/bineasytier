/* @brief 实例列表：显示网络配置实例、支持新建/导入配置、右键菜单（重命名/删除）及配置启动/停止控制 */
/*
 * InstanceList.qml - 实例列表
 *
 * 主要功能：
 * - 显示网络配置列表（ListView），支持选中、播放/停止切换
 * - 新建/导入配置入口
 * - 右键菜单（重命名、删除）及对应弹窗
 *
 * 依赖的单例：
 * - ConfigListModel      配置列表数据模型
 * - NetworkPageViewModel 当前页面状态
 * - FontHelper           小字体辅助
 *
 * Swb 控件迁移页：选中项以 accent 底色块表达（无边框），运行状态以状态色指示条表达。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/* @brief 实例列表根容器，包含配置列表和操作按钮 */
Rectangle {
    id: root

    color: SwbTheme.background
    implicitWidth: 200
    implicitHeight: 400

    Theme { id: appTheme }

    /* 选中指定配置实例，触发右侧面板加载 */
    signal configSelected(string instanceName)
    /* 请求新建一个配置实例 */
    signal createRequested()
    /* 请求删除指定配置实例 */
    signal deleteRequested(string instanceName)
    /* 请求重命名指定配置实例 */
    signal renameRequested(string instanceName, string newDisplayName)
    /* 请求启动指定配置实例 */
    signal startRequested(string instanceName)
    /* 请求停止指定配置实例 */
    signal stopRequested(string instanceName)
    /* 请求打开导入配置文件对话框 */
    signal importRequested()
    /* 请求返回总览页（面包屑返回） */
    signal backRequested()

    /* 待删除的实例名，弹窗确认后执行删除 */
    property string pendingDeleteInstance: ""
    /* 待重命名的实例名，弹窗确认后执行重命名 */
    property string pendingRenameInstance: ""

    /* 刚完成复制操作的实例名，用于卡片 IP 文本的短暂反馈 */
    property string copiedInstance: ""

    /* 隐藏辅助输入框：实现跨平台剪贴板复制 */
    TextInput {
        id: clipboardHelper
        visible: false
        width: 0
        height: 0
    }

    /* 复制反馈定时器：1.5s 后恢复 IP 文本显示 */
    Timer {
        id: copyFeedbackTimer
        interval: 1500
        onTriggered: root.copiedInstance = ""
    }

    /* 复制实例虚拟 IP 到剪贴板并给出短暂反馈 */
    function copyInstanceIp(instanceName, ip) {
        clipboardHelper.text = ip
        clipboardHelper.selectAll()
        clipboardHelper.copy()
        root.copiedInstance = instanceName
        copyFeedbackTimer.restart()
    }

    /* 弹出删除确认对话框，绑定待删除实例名 */
    function requestDelete(instanceName, labelText) {
        root.pendingDeleteInstance = instanceName
        deleteDialog.messageText = qsTr("确定要删除配置「%1」吗？此操作不可撤销。").arg(labelText)
        deleteDialog.open()
    }

    /* 弹出重命名对话框，预填当前名称 */
    function requestRename(instanceName, labelText) {
        root.pendingRenameInstance = instanceName
        renameField.text = labelText
        renameDialog.open()
    }

    /* 选中并加载指定配置实例到右侧编辑面板 */
    function selectInstance(instanceName) {
        root.configSelected(instanceName)
    }

    // ============================================
    // 删除确认对话框
    // ============================================
    SwbDialog {
        id: deleteDialog
        title: qsTr("删除配置")
        standardButtons: Dialog.Yes | Dialog.No
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 48 : 320)

        property string messageText: ""

        SwbLabel {
            text: deleteDialog.messageText
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 320
        }

        onAccepted: {
            if (root.pendingDeleteInstance !== "") {
                root.deleteRequested(root.pendingDeleteInstance)
                root.pendingDeleteInstance = ""
            }
        }
        onRejected: root.pendingDeleteInstance = ""
    }

    // ============================================
    // 重命名对话框
    // ============================================
    SwbDialog {
        id: renameDialog
        title: qsTr("重命名配置")
        standardButtons: Dialog.Ok | Dialog.Cancel
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, parent ? parent.width - 48 : 360)

        SwbTextField {
            id: renameField
            width: parent.width
            placeholderText: qsTr("请输入新的配置名称")
        }

        onOpened: {
            renameField.forceActiveFocus()
            renameField.selectAll()
        }
        onAccepted: {
            var newName = renameField.text.trim()
            if (newName === "" || root.pendingRenameInstance === "") {
                root.pendingRenameInstance = ""
                return
            }
            root.renameRequested(root.pendingRenameInstance, newName)
            root.pendingRenameInstance = ""
        }
        onRejected: root.pendingRenameInstance = ""
    }

    // ============================================
    // 主体布局
    // ============================================
    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: SwbTheme.spaceLg
        anchors.leftMargin: SwbTheme.spaceSm
        anchors.rightMargin: SwbTheme.spaceSm
        anchors.bottomMargin: SwbTheme.spaceMd
        spacing: SwbTheme.spaceMd

        // 返回总览入口：面包屑式返回，点击回到总览卡片页
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: -SwbTheme.spaceXs
            spacing: SwbTheme.spaceXs

            Rectangle {
                id: backButton

                Layout.preferredWidth: backRow.implicitWidth + 12
                Layout.preferredHeight: 22
                radius: 6
                color: backHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.06)
                                         : "transparent"

                Behavior on color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
                }

                HoverHandler {
                    id: backHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    onTapped: root.backRequested()
                }

                Row {
                    id: backRow
                    anchors.centerIn: parent
                    spacing: 3

                    SwbLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "‹"
                        font.pixelSize: 14
                        color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
                    }

                    SwbLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("总览")
                        font.pixelSize: 12
                        color: backHover.hovered ? SwbTheme.primary : SwbTheme.mutedForeground
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        // 标题
        SwbLabel {
            text: qsTr("实例列表")
            font.pixelSize: 20
            font.bold: true
            color: SwbTheme.foreground
        }

        // 空状态引导卡片：浅灰底 + 虚线边框 + 说明文案 + 新建主操作
        Rectangle {
            visible: configListView.count === 0
            Layout.fillWidth: true
            height: emptyGuideColumn.implicitHeight + 40
            radius: SwbTheme.radiusSm
            color: SwbTheme.withAlpha(SwbTheme.mutedForeground, 0.05)

            Canvas {
                id: emptyGuideBorder
                anchors.fill: parent
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.strokeStyle = SwbTheme.border
                    ctx.lineWidth = 1
                    ctx.setLineDash([4, 3])
                    var r = SwbTheme.radiusSm
                    var w = width - 1, h = height - 1
                    ctx.beginPath()
                    ctx.moveTo(r, 0.5)
                    ctx.lineTo(w - r, 0.5)
                    ctx.quadraticCurveTo(w, 0.5, w, r + 0.5)
                    ctx.lineTo(w, h - r)
                    ctx.quadraticCurveTo(w, h, w - r, h)
                    ctx.lineTo(r, h)
                    ctx.quadraticCurveTo(0.5, h, 0.5, h - r)
                    ctx.lineTo(0.5, r + 0.5)
                    ctx.quadraticCurveTo(0.5, 0.5, r, 0.5)
                    ctx.stroke()
                }
            }

            ColumnLayout {
                id: emptyGuideColumn
                anchors.fill: parent
                anchors.margins: SwbTheme.spaceLg
                spacing: SwbTheme.spaceMd

                SwbLabel {
                    text: qsTr("还没有网络配置")
                    font.bold: true
                    color: SwbTheme.foreground
                    Layout.alignment: Qt.AlignHCenter
                }

                SwbLabel {
                    text: qsTr("新建配置或从文件 / URL 导入，\n即可开始组网")
                    font: FontHelper.smallFont
                    color: SwbTheme.mutedForeground
                    horizontalAlignment: Text.AlignHCenter
                    Layout.alignment: Qt.AlignHCenter
                }

                SwbButton {
                    text: qsTr("新建配置")
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    onClicked: root.createRequested()
                }
            }
        }

        // 配置列表
        ListView {
            id: configListView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: ConfigListModel

            ScrollBar.vertical: SwbScrollBar {}

            // 列表项代理：紧凑行 —— 状态点 + 名称 / 状态副行 + 右侧圆形启停按钮，
            // 选中项以浅强调色底 + 描边表达，不再堆叠胶囊与分隔线
            delegate: Rectangle {
                id: itemRoot

                width: configListView.width
                height: 60
                radius: SwbTheme.radiusSm
                color: itemRoot.isSelected
                       ? SwbTheme.accent
                       : (itemHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.035)
                                            : "transparent")
                border.width: 1
                border.color: itemRoot.isSelected ? SwbTheme.ring : "transparent"

                Behavior on color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
                }
                Behavior on border.color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
                }

                property string instanceName: model.instanceName
                property string labelText: model.displayName || model.instanceName
                property bool isRunning: model.running || false
                property int runState: model.runState || 0
                // 启动/停止过渡期间禁止重复启停操作（ConfigRunState: Starting=1, Stopping=3）
                property bool isBusy: runState === 1 || runState === 3
                // 外部实例：daemon 中存在但本地配置列表中没有的实例
                property bool isExternal: model.isExternal || false
                // 状态主色（运行=绿，过渡=橙，错误=红，停止=灰）
                readonly property color statusColor: runState === 4 ? appTheme.statusRed
                     : isBusy ? appTheme.statusOrange
                     : isRunning ? appTheme.statusGreen
                     : SwbTheme.mutedForeground
                // 状态文案（完整状态，区分启动/停止过渡与错误）
                readonly property string statusText: {
                    if (isExternal)
                        return qsTr("外部实例")
                    if (runState === 1)
                        return qsTr("启动中…")
                    if (runState === 3)
                        return qsTr("停止中…")
                    if (runState === 4)
                        return qsTr("运行错误")
                    return qsTr("未运行")
                }
                // 判断是否与 ViewModel 当前编辑的配置一致
                readonly property bool isSelected:
                    NetworkPageViewModel.currentInstanceName === instanceName

                HoverHandler {
                    id: itemHover
                    cursorShape: Qt.PointingHandCursor
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: function(mouse) {
                        if (mouse.button === Qt.LeftButton) {
                            root.selectInstance(instanceName)
                        } else {
                            root.selectInstance(instanceName)
                            // 外部实例无右键菜单（重命名/删除对无本地配置的实例无意义）
                            if (!isExternal)
                                contextMenu.popup()
                        }
                    }
                    onPressAndHold: {
                        root.selectInstance(instanceName)
                        if (!isExternal)
                            contextMenu.popup()
                    }

                    SwbMenu {
                        id: contextMenu
                        SwbMenuItem {
                            text: qsTr("重命名")
                            onTriggered: root.requestRename(instanceName, labelText)
                        }
                        SwbMenuItem {
                            text: qsTr("删除")
                            variant: "destructive"
                            onTriggered: root.requestDelete(instanceName, labelText)
                        }
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    anchors.topMargin: 8
                    anchors.bottomMargin: 8
                    spacing: 8

                    // 状态点：运行绿 / 过渡橙 / 错误红 / 停止灰
                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        width: 7
                        height: 7
                        radius: 4
                        color: itemRoot.statusColor

                        // 运行中加一圈淡光晕，一眼区分在线项
                        Rectangle {
                            anchors.centerIn: parent
                            width: 15
                            height: 15
                            radius: 8
                            color: SwbTheme.withAlpha(itemRoot.statusColor, 0.18)
                            visible: itemRoot.isRunning && !itemRoot.isBusy && itemRoot.runState !== 4
                        }
                    }

                    // 名称 + 副行
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 1

                        SwbLabel {
                            Layout.fillWidth: true
                            text: itemRoot.labelText
                            font.pixelSize: 13
                            font.weight: itemRoot.isSelected ? Font.DemiBold : Font.Normal
                            color: SwbTheme.foreground
                            elide: Text.ElideRight
                        }

                        // 副行：运行中显示 IP / 节点 / 延迟，未运行显示状态文案
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            SwbLabel {
                                visible: !itemRoot.isRunning
                                text: itemRoot.statusText
                                font.pixelSize: 11
                                color: itemRoot.runState === 4 ? appTheme.statusRed
                                     : itemRoot.isBusy ? appTheme.statusOrange
                                     : SwbTheme.mutedForeground
                            }

                            // 虚拟 IP（点击复制）
                            SwbLabel {
                                id: ipLabel
                                visible: itemRoot.isRunning && model.virtualIp !== ""
                                text: root.copiedInstance === itemRoot.instanceName
                                      ? qsTr("已复制 ✓")
                                      : model.virtualIp
                                font.pixelSize: 11
                                color: root.copiedInstance === itemRoot.instanceName
                                       ? appTheme.statusGreen : SwbTheme.mutedForeground

                                HoverHandler {
                                    cursorShape: Qt.PointingHandCursor
                                }
                                TapHandler {
                                    onTapped: root.copyInstanceIp(itemRoot.instanceName, model.virtualIp)
                                }
                            }

                            // 节点数 / 最快延迟
                            SwbLabel {
                                visible: itemRoot.isRunning
                                text: {
                                    const parts = []
                                    if (model.nodeCount > 1)
                                        parts.push(qsTr("%1 节点").arg(model.nodeCount))
                                    if (model.latencyMs >= 0)
                                        parts.push(qsTr("%1ms").arg(model.latencyMs))
                                    return parts.join(" · ")
                                }
                                font.pixelSize: 11
                                color: SwbTheme.mutedForeground
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }

                    // 悬浮快捷操作：定宽占位，仅淡入淡出。
                    // 不用 visible 折叠，否则 hover 时按钮插入布局会把右侧圆形启停按钮挤走，
                    // 鼠标停在启停按钮上时点击会落到别处（误触删除）
                    Item {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.preferredWidth: 50
                        Layout.preferredHeight: 22
                        // 始终占据 50px 宽度（仅改透明度），保证右侧启停按钮位置恒定
                        opacity: itemHover.hovered && !itemRoot.isExternal ? 1.0 : 0.0

                        Behavior on opacity {
                            NumberAnimation { duration: SwbTheme.animationDuration }
                        }

                        Row {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 6

                            IconToolButton {
                                iconSource: "qrc:/icons/edit.svg"
                                iconTint: hoverEdit.hovered ? SwbTheme.primary
                                                            : SwbTheme.mutedForeground
                                iconSize: 13
                                buttonSize: 22
                                flat: true
                                enabled: itemHover.hovered
                                onClicked: root.requestRename(instanceName, labelText)

                                HoverHandler {
                                    id: hoverEdit
                                    cursorShape: Qt.PointingHandCursor
                                }

                                SwbToolTip {
                                    text: qsTr("重命名")
                                    visible: parent.hovered
                                }
                            }

                            IconToolButton {
                                iconSource: "qrc:/icons/delete.svg"
                                iconTint: hoverDelete.hovered ? SwbTheme.destructive
                                                              : SwbTheme.mutedForeground
                                iconSize: 13
                                buttonSize: 22
                                flat: true
                                enabled: itemHover.hovered
                                onClicked: root.requestDelete(instanceName, labelText)

                                HoverHandler {
                                    id: hoverDelete
                                    cursorShape: Qt.PointingHandCursor
                                }

                                SwbToolTip {
                                    text: qsTr("删除")
                                    visible: parent.hovered
                                }
                            }
                        }
                    }

                    // 圆形启停按钮：描边圆环 + 播放/停止图标
                    Rectangle {
                        id: powerButton

                        Layout.alignment: Qt.AlignVCenter
                        width: 30
                        height: 30
                        radius: 15
                        color: powerHover.hovered
                               ? SwbTheme.withAlpha(itemRoot.isRunning ? appTheme.statusRed : SwbTheme.primary, 0.12)
                               : SwbTheme.popover
                        border.width: 1
                        border.color: powerHover.hovered || itemRoot.isRunning
                                      ? SwbTheme.withAlpha(itemRoot.isRunning ? appTheme.statusRed : SwbTheme.primary, 0.55)
                                      : SwbTheme.border
                        opacity: itemRoot.isBusy ? 0.5 : 1.0

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }
                        Behavior on border.color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        IconImage {
                            anchors.centerIn: parent
                            source: itemRoot.isRunning ? "qrc:/icons/stop.svg" : "qrc:/icons/play.svg"
                            color: itemRoot.isRunning ? appTheme.statusRed : SwbTheme.primary
                            sourceSize.width: 13
                            sourceSize.height: 13
                            width: 13
                            height: 13
                            fillMode: Image.PreserveAspectFit
                        }

                        HoverHandler {
                            id: powerHover
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            enabled: !itemRoot.isBusy
                            onTapped: {
                                root.selectInstance(instanceName)
                                if (itemRoot.isRunning)
                                    root.stopRequested(instanceName)
                                else
                                    root.startRequested(instanceName)
                            }
                        }
                    }
                }
            }
        }

        // 底部操作按钮区：小号按钮避免英文译文在窄面板上被裁切
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            SwbButton {
                Layout.fillWidth: true
                size: "sm"
                text: qsTr("新建配置")
                onClicked: root.createRequested()
            }

            SwbButton {
                Layout.fillWidth: true
                size: "sm"
                text: qsTr("导入配置")
                variant: "outline"
                onClicked: importRequested()
            }
        }
    }
}
