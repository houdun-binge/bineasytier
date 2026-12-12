/*
 * 网络运行状态页
 *
 * 两个标签页：运行状态（实时流量 + 在线节点列表）与运行日志。
 * 底部工具栏常驻两个标签页之上：本机虚拟 IP 复制、临时密钥管理、导出日志。
 *
 * 流量曲线与节点行分别在 components/runtime 下自成一格：
 * 前者要维护采样历史与画布，后者是列表 delegate，放在页面里只会让这一层
 * 夹着两百行与页面布局无关的代码。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import BinEasyTier

ColumnLayout {
    id: root

    Layout.fillWidth: true
    Layout.fillHeight: true
    spacing: 0

    /// 本机虚拟 IP：网络运行时非空。依赖 count 变化，节点上线后自动刷新
    readonly property string localIp: VpnRuntimeService.nodeInfoModel.count > 0
                                      ? VpnRuntimeService.nodeInfoModel.localVirtualIp()
                                      : ""

    /// 是否有节点信息：空态与内容区互斥
    readonly property bool hasNodes: VpnRuntimeService.nodeInfoModel.count > 0
    /// 用户节点数 / 服务器节点数：标题行的分类摘要，来自模型的分段计数
    readonly property int userNodes: VpnRuntimeService.nodeInfoModel.userNodesCount
    readonly property int serverNodes: VpnRuntimeService.nodeInfoModel.serverNodesCount
    /// 是否有运行日志
    readonly property bool hasLogs: VpnRuntimeService.daemonLogModel.count > 0

    // ==================== 标签栏 ====================
    // 与配置编辑页同一套边距：顶部 8、左右 16，指示条只覆盖文字宽度
    BinEasytierTabBar {
        id: tabBar

        objectName: "tabBar"
        Layout.fillWidth: true
        Layout.topMargin: BinEasytierTheme.spaceSm
        Layout.leftMargin: BinEasytierTheme.spaceLg
        Layout.rightMargin: BinEasytierTheme.spaceLg
        variant: "line"

        // 两个标签等分内容区宽度。绑定页面根宽而非 tabBar.width：
        // 后者经 implicitWidth 依赖子项宽度，会形成绑定循环
        readonly property int tabWidth: (root.width - BinEasytierTheme.spaceLg * 2) / 2

        BinEasytierTabButton {
            text: qsTr("运行状态")
            width: tabBar.tabWidth
        }

        BinEasytierTabButton {
            text: qsTr("运行日志")
            width: tabBar.tabWidth
        }
    }

    BinEasytierDivider {}

    // ==================== 标签内容 ====================
    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: tabBar.currentIndex

        // ---- 标签页 1：运行状态 ----
        Item {
            // 内容与空态互斥：内容铺满交布局管，空态直接居中于 Item。
            // 空态放进 ColumnLayout 再 anchors 会被布局告警（anchors 与 layout 冲突）
            ColumnLayout {
                visible: root.hasNodes
                anchors.fill: parent
                anchors.margins: BinEasytierTheme.spaceLg
                spacing: BinEasytierTheme.spaceMd

                // 内嵌浅表面：详情页本身已是白色卡片，不再套第二层描边卡
                TrafficPanel {
                    objectName: "trafficPanel"
                    Layout.fillWidth: true
                }

                // 节点列表标题行：数量 + 分类摘要 + 段内延迟排序开关
                // 计数标签弹性收缩（elide），窄窗口时优先省略文字，
                // 保证行尾的排序开关永远留在卡片边框内
                RowLayout {
                    visible: root.hasNodes
                    Layout.fillWidth: true
                    spacing: BinEasytierTheme.spaceSm

                    BinEasytierLabel {
                        text: qsTr("在线节点（%1）").arg(VpnRuntimeService.nodeInfoModel.count)
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: BinEasytierTheme.foreground
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        elide: Text.ElideRight
                    }

                    // 分类摘要：与列表分段一一对应，列表滚离段头时这里仍是全貌
                    BinEasytierLabel {
                        visible: userNodes > 0
                        text: qsTr("用户 %1").arg(userNodes)
                        font.pixelSize: 11
                        color: BinEasytierNodeKind.tint(BinEasytierNodeKind.user)
                    }

                    BinEasytierLabel {
                        visible: userNodes > 0 && serverNodes > 0
                        text: "·"
                        font.pixelSize: 11
                        color: BinEasytierTheme.faintForeground
                    }

                    BinEasytierLabel {
                        visible: serverNodes > 0
                        text: qsTr("服务器 %1").arg(serverNodes)
                        font.pixelSize: 11
                        color: BinEasytierNodeKind.tint(BinEasytierNodeKind.server)
                    }

                    BinEasytierLabel {
                        text: qsTr("段内按延迟")
                        font.pixelSize: 11
                        color: BinEasytierTheme.mutedForeground
                    }

                    BinEasytierSwitch {
                        id: sortLatencySwitch

                        checked: VpnRuntimeService.nodeInfoModel.sortByLatency
                        onToggled: VpnRuntimeService.nodeInfoModel.sortByLatency = checked
                        // 轨道对齐内容右基线：开关控件盒自带 rightPadding（6px），
                        // 直接给 spaceMd 会让轨道比行内延迟/流量再右移 6px，
                        // 于是标题行与列表看起来各排各的
                        Layout.rightMargin: BinEasytierTheme.spaceMd - sortLatencySwitch.rightPadding
                    }
                }

                ListView {
                    id: nodeListView

                    objectName: "nodeListView"
                    visible: root.hasNodes
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: VpnRuntimeService.nodeInfoModel
                    spacing: BinEasytierTheme.spaceXs
                    clip: true

                    ScrollBar.vertical: BinEasytierScrollBar {}

                    delegate: NodeInfoRow {}
                }
            }

            BinEasytierEmptyState {
                anchors.centerIn: parent
                visible: !root.hasNodes
                icon: "qrc:/icons/network-running.svg"
                title: qsTr("暂无节点信息")
                hint: qsTr("网络启动并与其他节点建立连接后，这里会显示在线节点、延迟与实时流量。")
            }
        }

        // ---- 标签页 2：运行日志 ----
        Item {
            ColumnLayout {
                visible: root.hasLogs
                anchors.fill: parent
                anchors.margins: BinEasytierTheme.spaceLg
                spacing: BinEasytierTheme.spaceMd

                // 与流量面板同款内嵌浅表面，文本避开滚动条边界
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: BinEasytierTheme.radiusSm
                    color: BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.028)
                    clip: true

                    BinEasytierScrollView {
                        anchors.fill: parent
                        anchors.margins: 12
                        clip: true

                        BinEasytierTextArea {
                            id: runtimeLogTextArea

                            text: VpnRuntimeService.daemonLogModel.plainText
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAnywhere
                            font.pixelSize: 12
                            // 日志展示用无背景纯文本形态
                            background: null

                            // 新日志到达后贴底，否则用户永远停在历史位置
                            onTextChanged: cursorPosition = length
                        }
                    }
                }
            }

            BinEasytierEmptyState {
                anchors.centerIn: parent
                visible: !root.hasLogs
                icon: "qrc:/icons/log.svg"
                title: qsTr("暂无日志")
                hint: qsTr("网络运行后，daemon 输出的日志会实时滚动显示在这里。")
            }
        }
    }

    // ==================== 底部工具栏 ====================
    BinEasytierDivider {
        Layout.leftMargin: BinEasytierTheme.spaceLg
        Layout.rightMargin: BinEasytierTheme.spaceLg
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: BinEasytierTheme.spaceLg
        Layout.rightMargin: BinEasytierTheme.spaceLg
        Layout.topMargin: BinEasytierTheme.spaceMd
        Layout.bottomMargin: BinEasytierTheme.spaceMd
        spacing: BinEasytierTheme.spaceSm

        // 本机虚拟 IP 快捷复制：按钮文字短暂切到「已复制」作反馈
        BinEasytierButton {
            id: copyIpButton

            visible: root.localIp !== ""
            variant: "outline"
            text: copyFeedbackTimer.running ? qsTr("已复制 ✓")
                                            : qsTr("复制虚拟IP：%1").arg(root.localIp)
            onClicked: {
                clipboard.copy(root.localIp)
                copyFeedbackTimer.restart()
            }

            Timer {
                id: copyFeedbackTimer
                interval: 1500
            }
        }

        Item { Layout.fillWidth: true }

        BinEasytierButton {
            variant: "outline"
            text: qsTr("管理临时节点密钥")
            enabled: NetworkPageViewModel.currentInstanceSecureMode
            onClicked: {
                // 懒加载：active 同步创建实例后立即 open
                //（onLoaded 时机 Dialog 尚未 attach Overlay，open 不生效）
                manageCredentialDialogLoader.active = true
                manageCredentialDialogLoader.item.open()
            }
        }

        BinEasytierButton {
            text: qsTr("导出日志")
            onClicked: exportLogDialog.open()
        }
    }

    // 隐藏的剪贴板写入器：本机虚拟 IP 复制走它
    BinEasytierClipboard { id: clipboard }

    // 临时密钥对话框：用到时创建，关闭即卸载
    Component {
        id: manageCredentialDialogComponent

        CredentialManageDialog {
            onClosed: manageCredentialDialogLoader.active = false
        }
    }

    Loader {
        id: manageCredentialDialogLoader

        active: false
        sourceComponent: manageCredentialDialogComponent
    }

    FileDialog {
        id: exportLogDialog

        title: qsTr("导出日志")
        nameFilters: [qsTr("日志文件 (*.log)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.SaveFile
        currentFile: AppState.homeDirectory + "/bineasytier.log"
        onAccepted: {
            // 导出失败（无运行日志/不可写）此前被静默丢弃，这里给出统一提示
            if (!VpnRuntimeService.exportLog(selectedFile.toString()))
                AppState.showError(qsTr("日志导出失败：当前实例没有可导出的运行日志，或目标文件不可写。"))
        }
    }
}
