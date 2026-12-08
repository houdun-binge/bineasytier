/* @brief 设置页面：应用行为（自启/回连/隐藏服务节点/更新检查）、日志设置、版本信息与危险操作 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

/*
 * 设置页
 *
 * 四张卡片：行为设置、日志设置、版本信息、危险操作。
 * 卡片标题走 BinEasytierSectionTitle，分组之间用 BinEasytierDivider，
 * 四个开关行走 BinEasytierToggleRow，三个确认框走 BinEasytierConfirmDialog——
 * 这些结构原本在本文件里各写了一遍（分隔线 5 次、开关行 4 次、对话框 3 次）。
 */
Rectangle {
    id: root

    color: BinEasytierTheme.background

    /* 说明性文字颜色，用于开关下方的补充说明 */
    readonly property color dimTextColor: BinEasytierTheme.mutedForeground

    /* 卡片通用左右边距，统一页面栅格 */
    readonly property int pageMargin: BinEasytierTheme.spaceXl

    BinEasytierScrollView {
        id: scrollView

        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: BinEasytierTheme.spaceLg

            // ==================== 页面标题 ====================
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: root.pageMargin
                Layout.leftMargin: root.pageMargin
                Layout.rightMargin: root.pageMargin
                spacing: BinEasytierTheme.spaceSm

                BinEasytierLabel {
                    text: qsTr("设置")
                    font.pixelSize: 22
                    font.bold: true
                    color: BinEasytierTheme.foreground
                }

                BinEasytierLabel {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: 3
                    text: qsTr("应用偏好与维护")
                    font.pixelSize: 12
                    color: BinEasytierTheme.mutedForeground
                }

                Item { Layout.fillWidth: true }
            }

            // ==================== 行为设置 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: root.pageMargin
                Layout.rightMargin: root.pageMargin
                density: "roomy"
                contentSpacing: BinEasytierTheme.spaceMd

                BinEasytierSectionTitle { text: qsTr("行为设置") }

                // ---- 开机自启 ----
                BinEasytierToggleRow {
                    id: autoStartRow

                    label: qsTr("开机自启")
                    hint: qsTr("开机自动启动前端 GUI 程序")
                    checked: SettingsViewModel.autoStart

                    Component.onCompleted: SettingsViewModel.refreshAutoStart()

                    onToggled: function(state) {
                        // 设置失败：重建到 ViewModel 的声明式绑定，让开关回到真实状态
                        if (!SettingsViewModel.setAutoStart(state))
                            checked = Qt.binding(function() { return SettingsViewModel.autoStart })
                    }
                }

                BinEasytierDivider {}

                // ---- 自动回连 ----
                BinEasytierToggleRow {
                    id: autoReconnectRow

                    label: qsTr("自动回连")
                    hint: qsTr("程序启动时自动连接上次退出时正在运行的网络")
                    checked: SettingsViewModel.autoReconnect
                    switchEnabled: BackendStatusViewModel.connected
                                   && !BackendStatusViewModel.connecting
                                   && !SettingsViewModel.autoReconnectBusy

                    onToggled: function(state) { SettingsViewModel.setAutoReconnectEnabled(state) }
                }

                BinEasytierDivider {}

                // ---- 隐藏服务节点 ----
                BinEasytierToggleRow {
                    label: qsTr("隐藏服务节点")
                    hint: qsTr("运行状态页面不显示服务器节点的信息")
                    checked: SettingsViewModel.hideServerNodes
                    onToggled: function(state) { SettingsViewModel.hideServerNodes = state }
                }

                BinEasytierDivider {}

                // ---- 自动检查更新（含当前版本与手动检查）----
                BinEasytierToggleRow {
                    label: qsTr("自动检查更新")
                    hint: qsTr("程序启动时自动检查更新，有新版本时通知")
                    checked: SettingsViewModel.autoCheckUpdates
                    onToggled: function(state) { SettingsViewModel.autoCheckUpdates = state }
                }

                BinEasytierDivider {}

                RowLayout {
                    Layout.fillWidth: true
                    spacing: BinEasytierTheme.spaceSm

                    BinEasytierLabel {
                        text: qsTr("当前版本 %1").arg(SettingsViewModel.frontendVersion)
                        font.pixelSize: 11
                        color: root.dimTextColor
                    }

                    Item { Layout.fillWidth: true }

                    BinEasytierButton {
                        text: SettingsViewModel.updateCheckBusy ? qsTr("检查中…") : qsTr("检查更新")
                        variant: "outline"
                        size: "sm"
                        enabled: !SettingsViewModel.updateCheckBusy
                        Layout.preferredWidth: 96
                        onClicked: SettingsViewModel.checkForUpdates()
                    }
                }
            }

            // ==================== 日志设置 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: root.pageMargin
                Layout.rightMargin: root.pageMargin
                density: "roomy"
                contentSpacing: BinEasytierTheme.spaceMd

                BinEasytierSectionTitle { text: qsTr("日志设置") }

                // 字段行：标签在左吃满宽度、控件在右定宽，读起来像一张参数表
                RowLayout {
                    Layout.fillWidth: true
                    spacing: BinEasytierTheme.spaceMd

                    BinEasytierLabel {
                        Layout.fillWidth: true
                        text: qsTr("日志输出等级")
                    }

                    BinEasytierComboBox {
                        Layout.preferredWidth: 160
                        model: [qsTr("信息"), qsTr("警告"), qsTr("错误"), qsTr("关闭")]
                        currentIndex: SettingsViewModel.logLevel
                        onActivated: SettingsViewModel.logLevel = currentIndex
                    }
                }

                BinEasytierDivider {}

                RowLayout {
                    Layout.fillWidth: true
                    spacing: BinEasytierTheme.spaceMd

                    BinEasytierLabel {
                        Layout.fillWidth: true
                        text: qsTr("最大日志保存条数")
                    }

                    BinEasytierSpinBox {
                        Layout.preferredWidth: 160
                        from: 1
                        to: 1000
                        value: SettingsViewModel.maxLogEntries
                        onValueModified: SettingsViewModel.maxLogEntries = value
                    }
                }
            }

            // ==================== 版本信息 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: root.pageMargin
                Layout.rightMargin: root.pageMargin
                density: "roomy"
                contentSpacing: BinEasytierTheme.spaceXs

                // 版本探测会起一次 `bineasytier-daemon --version`，只在首次进页面跑
                Component.onCompleted: SettingsViewModel.refreshDaemonVersion()

                BinEasytierSectionTitle {
                    text: qsTr("版本信息")
                    Layout.bottomMargin: BinEasytierTheme.spaceXs
                }

                BinEasytierLabel {
                    text: qsTr("BinEasyTier %1 (Desktop)").arg(SettingsViewModel.frontendVersion)
                    font.pixelSize: 13
                    color: BinEasytierTheme.foreground
                }

                // 后端版本取自二进制自身，用户只升级了客户端时会与内核版本不一致，
                // 两行都显示才能解释「功能在界面里、后端没有」这类问题
                BinEasytierLabel {
                    text: SettingsViewModel.daemonVersion !== ""
                          ? qsTr("后端服务 bineasytier-daemon %1").arg(SettingsViewModel.daemonVersion)
                          : qsTr("后端服务 未安装或不可用")
                    font.pixelSize: 11
                    color: root.dimTextColor
                }

                BinEasytierLabel {
                    text: qsTr("组网内核 EasyTier %1").arg(SettingsViewModel.daemonKernelVersion)
                    font.pixelSize: 11
                    color: root.dimTextColor
                }
            }

            // ==================== 危险操作 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: root.pageMargin
                Layout.rightMargin: root.pageMargin
                density: "roomy"
                contentSpacing: BinEasytierTheme.spaceMd
                borderColor: BinEasytierTheme.withAlpha(BinEasytierTheme.destructive, 0.4)

                // 进入页面时刷新后端按钮状态
                Component.onCompleted: DangerousOperationViewModel.refreshDaemonStatus()

                BinEasytierSectionTitle {
                    text: qsTr("危险操作")
                    color: BinEasytierTheme.destructive
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: BinEasytierTheme.spaceSm

                    BinEasytierLabel {
                        Layout.fillWidth: true
                        text: qsTr("维护后端服务，或清空全部本地数据")
                        font.pixelSize: 11
                        color: root.dimTextColor
                        wrapMode: Text.WordWrap
                    }

                    // 后端安装/卸载：按钮文本与动作随后端状态切换
                    BinEasytierButton {
                        text: DangerousOperationViewModel.daemonInstalled ? qsTr("卸载后端") : qsTr("安装后端")
                        variant: "outline"
                        enabled: DangerousOperationViewModel.daemonOperationEnabled
                                 && !DangerousOperationViewModel.busy
                        Layout.preferredWidth: 108
                        onClicked: {
                            const target = DangerousOperationViewModel.daemonInstalled ? uninstallDialog
                                                                                       : installDialog
                            target.open()
                        }
                    }

                    BinEasytierButton {
                        text: qsTr("清空配置")
                        variant: "destructive"
                        enabled: !DangerousOperationViewModel.busy
                        Layout.preferredWidth: 108
                        onClicked: clearConfirmDialog.open()
                    }
                }
            }

            // 版权信息
            BinEasytierLabel {
                text: qsTr("BinEasyTier 独立优化版本")
                font: FontHelper.smallFont
                color: root.dimTextColor
                Layout.alignment: Qt.AlignHCenter
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: BinEasytierTheme.spaceMd
            }

            // 底部留白
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: BinEasytierTheme.spaceXl
            }
        }
    }

    // ========== 危险操作确认对话框 ==========
    // 三者只差标题、正文与动作，共用一次确认框定义
    BinEasytierConfirmDialog {
        id: installDialog
        title: qsTr("安装后端")
        question: qsTr("将把后端 bineasytier-daemon 注册为系统服务并启动，需要管理员权限。\n\n是否继续？")
        onConfirmed: DangerousOperationViewModel.performDaemonOperation()
    }

    BinEasytierConfirmDialog {
        id: uninstallDialog
        title: qsTr("卸载后端")
        question: qsTr("将停止并卸载后端 bineasytier-daemon 系统服务，需要管理员权限。\n卸载后将无法连接 EasyTier VPN。\n\n是否继续？")
        onConfirmed: DangerousOperationViewModel.performDaemonOperation()
    }

    BinEasytierConfirmDialog {
        id: clearConfirmDialog
        title: qsTr("清空配置")
        question: qsTr("卸载配置需要先停止所有运行中的网络配置，然后清空全部数据（网络配置、收藏节点、日志、全局设置）。\n此操作不可恢复，操作完成后需要重启本程序。\n\n是否继续？")
        onConfirmed: DangerousOperationViewModel.clearAllData()
    }

    // 危险操作结果处理：仅失败时需要提示（成功时应用会自动退出）
    Connections {
        target: DangerousOperationViewModel
        function onOperationFinished(success, message) {
            if (!success)
                AppState.showError(message)
        }
    }

    // 自动回连失败：提示并让开关回到真实状态
    Connections {
        target: SettingsViewModel
        function onAutoReconnectOperationFailed(message) {
            AppState.showError(message)
            autoReconnectRow.checked = Qt.binding(function() { return SettingsViewModel.autoReconnect })
        }
    }
}
