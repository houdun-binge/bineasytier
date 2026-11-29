/* @brief 设置页面：管理应用行为设置（自启/回连）、日志设置、版本信息和关于链接，Swb 控件试点页 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier
import SwbControls

// 设置页面：应用行为、日志、版本信息和关于
/* @brief 设置页面根容器，以 Card 分区展示各类设置 */
Rectangle {
    id: root

    color: SwbTheme.background

    /* 说明性文字颜色，用于开关下方的补充说明 */
    readonly property color dimTextColor: SwbTheme.mutedForeground

    SwbScrollView {
        id: scrollView
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: SwbTheme.spaceLg

            // ==================== 页面标题 ====================
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: SwbTheme.spaceXl
                Layout.leftMargin: SwbTheme.spaceXl
                Layout.rightMargin: SwbTheme.spaceXl
                spacing: SwbTheme.spaceSm

                SwbLabel {
                    text: qsTr("设置")
                    font.pixelSize: 22
                    font.bold: true
                    color: SwbTheme.foreground
                }

                SwbLabel {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: 3
                    text: qsTr("应用偏好与维护")
                    font.pixelSize: 12
                    color: SwbTheme.mutedForeground
                }

                Item { Layout.fillWidth: true }
            }

            // ==================== 行为设置 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: SwbTheme.spaceXl
                Layout.rightMargin: SwbTheme.spaceXl
                density: "roomy"
                contentSpacing: SwbTheme.spaceMd

                SwbLabel {
                    text: qsTr("行为设置")
                    font.pixelSize: 14
                    font.bold: true
                    color: SwbTheme.foreground
                }

                // ---- 开机自启 ----
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true

                        SwbLabel {
                            Layout.fillWidth: true
                            text: qsTr("开机自启")
                        }

                        SwbSwitch {
                            id: autoStartSwitch
                            checked: SettingsViewModel.autoStart
                            Component.onCompleted: SettingsViewModel.refreshAutoStart()
                            onToggled: {
                                if (!SettingsViewModel.setAutoStart(checked)) {
                                    // 设置失败：恢复开关，重建到 ViewModel 的声明式绑定
                                    checked = Qt.binding(function() { return SettingsViewModel.autoStart })
                                }
                            }
                        }
                    }

                    SwbLabel {
                        text: qsTr("开机自动启动前端 GUI 程序")
                        font.pixelSize: 11
                        color: dimTextColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                // 分组分隔线：让「开关 + 说明」成组，组间留白一致
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
                }

                // ---- 自动回连 ----
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true

                        SwbLabel {
                            Layout.fillWidth: true
                            text: qsTr("自动回连")
                        }

                        SwbSwitch {
                            id: autoReconnectSwitch
                            checked: SettingsViewModel.autoReconnect
                            enabled: BackendStatusViewModel.connected
                                     && !BackendStatusViewModel.connecting
                                     && !SettingsViewModel.autoReconnectBusy
                            onToggled: SettingsViewModel.setAutoReconnectEnabled(checked)
                        }
                    }

                    SwbLabel {
                        text: qsTr("程序启动时自动连接上次退出时正在运行的网络")
                        font.pixelSize: 11
                        color: dimTextColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                Connections {
                    target: SettingsViewModel
                    function onAutoReconnectOperationFailed(message) {
                        AppState.showError(message)
                        autoReconnectSwitch.checked = Qt.binding(function() {
                            return SettingsViewModel.autoReconnect
                        })
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
                }

                // ---- 隐藏服务节点 ----
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true

                        SwbLabel {
                            Layout.fillWidth: true
                            text: qsTr("隐藏服务节点")
                        }

                        SwbSwitch {
                            checked: SettingsViewModel.hideServerNodes
                            onToggled: SettingsViewModel.hideServerNodes = checked
                        }
                    }

                    SwbLabel {
                        text: qsTr("运行状态页面不显示服务器节点的信息")
                        font.pixelSize: 11
                        color: dimTextColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
                }

                // ---- 自动检查更新 ----
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true

                        SwbLabel {
                            Layout.fillWidth: true
                            text: qsTr("自动检查更新")
                        }

                        SwbSwitch {
                            checked: SettingsViewModel.autoCheckUpdates
                            onToggled: SettingsViewModel.autoCheckUpdates = checked
                        }
                    }

                    SwbLabel {
                        text: qsTr("程序启动时自动检查更新，有新版本时通知")
                        font.pixelSize: 11
                        color: dimTextColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
                    }

                    // ---- 当前版本与手动检查 ----
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SwbTheme.spaceSm

                        SwbLabel {
                            text: qsTr("当前版本 %1").arg(SettingsViewModel.frontendVersion)
                            font.pixelSize: 11
                            color: dimTextColor
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        SwbButton {
                            text: SettingsViewModel.updateCheckBusy ? qsTr("检查中…") : qsTr("检查更新")
                            variant: "outline"
                            size: "sm"
                            enabled: !SettingsViewModel.updateCheckBusy
                            Layout.preferredWidth: 96
                            onClicked: SettingsViewModel.checkForUpdates()
                        }
                    }
                }
            }

            // ==================== 日志设置 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: SwbTheme.spaceXl
                Layout.rightMargin: SwbTheme.spaceXl
                density: "roomy"
                contentSpacing: SwbTheme.spaceMd

                SwbLabel {
                    text: qsTr("日志设置")
                    font.pixelSize: 14
                    font.bold: true
                    color: SwbTheme.foreground
                }

                // 字段行：标签在左、控件在右固定宽度，读起来像一张参数表
                RowLayout {
                    Layout.fillWidth: true
                    spacing: SwbTheme.spaceMd

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("日志输出等级")
                    }

                    SwbComboBox {
                        Layout.preferredWidth: 160
                        model: [qsTr("信息"), qsTr("警告"), qsTr("错误"), qsTr("关闭")]
                        currentIndex: SettingsViewModel.logLevel
                        onActivated: SettingsViewModel.logLevel = currentIndex
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: SwbTheme.withAlpha(SwbTheme.border, 0.7)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: SwbTheme.spaceMd

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("最大日志保存条数")
                    }

                    SwbSpinBox {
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
                Layout.leftMargin: SwbTheme.spaceXl
                Layout.rightMargin: SwbTheme.spaceXl
                density: "roomy"
                contentSpacing: SwbTheme.spaceXs

                SwbLabel {
                    text: qsTr("版本信息")
                    font.pixelSize: 14
                    font.bold: true
                    color: SwbTheme.foreground
                    Layout.bottomMargin: SwbTheme.spaceXs
                }

                SwbLabel {
                    text: qsTr("BinEasyTier %1 (Desktop)").arg(SettingsViewModel.frontendVersion)
                    font.pixelSize: 13
                    color: SwbTheme.foreground
                }

                SwbLabel {
                    text: qsTr("基于 EasyTier %1").arg(SettingsViewModel.easyTierVersion)
                    font.pixelSize: 11
                    color: dimTextColor
                }
            }

            // ==================== 危险操作 ====================
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: SwbTheme.spaceXl
                Layout.rightMargin: SwbTheme.spaceXl
                density: "roomy"
                contentSpacing: SwbTheme.spaceMd
                borderColor: SwbTheme.withAlpha(SwbTheme.destructive, 0.4)

                // 进入页面时刷新后端按钮状态
                Component.onCompleted: DangerousOperationViewModel.refreshDaemonStatus()

                SwbLabel {
                    text: qsTr("危险操作")
                    font.pixelSize: 14
                    font.bold: true
                    color: SwbTheme.destructive
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: SwbTheme.spaceSm

                    SwbLabel {
                        Layout.fillWidth: true
                        text: qsTr("维护后端服务，或清空全部本地数据")
                        font.pixelSize: 11
                        color: dimTextColor
                        wrapMode: Text.WordWrap
                    }

                    // 后端安装/卸载：按钮文本与动作随后端状态切换
                    SwbButton {
                        text: DangerousOperationViewModel.daemonInstalled ? qsTr("卸载后端") : qsTr("安装后端")
                        variant: "outline"
                        enabled: DangerousOperationViewModel.daemonOperationEnabled
                                 && !DangerousOperationViewModel.busy
                        Layout.preferredWidth: 108
                        onClicked: {
                            if (DangerousOperationViewModel.daemonInstalled)
                                uninstallDialog.open()
                            else
                                installDialog.open()
                        }
                    }

                    SwbButton {
                        text: qsTr("清空配置")
                        variant: "destructive"
                        enabled: !DangerousOperationViewModel.busy
                        Layout.preferredWidth: 108
                        onClicked: clearConfirmDialog.open()
                    }
                }
            }

            // 版权信息
            SwbLabel {
                text: qsTr("BinEasyTier 独立优化版本")
                font: FontHelper.smallFont
                color: dimTextColor
                Layout.alignment: Qt.AlignHCenter
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: SwbTheme.spaceMd
            }

            // 底部留白
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: SwbTheme.spaceXl
            }
        }
    }

    // ========== 危险操作确认对话框 ==========

    // 安装后端确认：安装包括注册并启动系统服务
    SwbDialog {
        id: installDialog
        title: qsTr("安装后端")
        standardButtons: Dialog.Yes | Dialog.No
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 48 : 320)

        SwbLabel {
            text: qsTr("将把后端 binet-daemon 注册为系统服务并启动，需要管理员权限。\n\n是否继续？")
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 320
        }

        onAccepted: DangerousOperationViewModel.performDaemonOperation()
    }

    // 卸载后端确认：卸载包括停止并移除服务
    SwbDialog {
        id: uninstallDialog
        title: qsTr("卸载后端")
        standardButtons: Dialog.Yes | Dialog.No
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 48 : 320)

        SwbLabel {
            text: qsTr("将停止并卸载后端 binet-daemon 系统服务，需要管理员权限。\n卸载后将无法连接 EasyTier VPN。\n\n是否继续？")
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 320
        }

        onAccepted: DangerousOperationViewModel.performDaemonOperation()
    }

    // 清空配置确认：先停止所有网络服务，再删除全部数据并退出
    SwbDialog {
        id: clearConfirmDialog
        title: qsTr("清空配置")
        standardButtons: Dialog.Yes | Dialog.No
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 48 : 320)

        SwbLabel {
            text: qsTr("卸载配置需要先停止所有运行中的网络配置，然后清空全部数据（网络配置、收藏节点、日志、全局设置）。\n此操作不可恢复，操作完成后需要重启本程序。\n\n是否继续？")
            wrapMode: Text.WordWrap
            width: parent ? parent.width : 320
        }

        onAccepted: DangerousOperationViewModel.clearAllData()
    }

    // 危险操作结果处理：仅失败时需要提示（成功时应用会自动退出）
    Connections {
        target: DangerousOperationViewModel
        function onOperationFinished(success, message) {
            if (!success)
                AppState.showError(message)
        }
    }
}
