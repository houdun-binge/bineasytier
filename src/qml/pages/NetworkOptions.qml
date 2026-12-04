/*
 * NetworkOptions.qml - 网络配置编辑器（数据驱动薄壳）
 *
 * 分工：本页只保留页面骨架（页签、底部动作、各类对话框）与页面级流程，
 * 页签内容由 ConfigFormTab 按 tabKey 渲染，字段控件由 BinetFormEntry 按 type 分发。
 *
 * 数据全部来自 ConfigEditorViewModel：
 * - formSections（CONSTANT）给出字段清单 / 类型 / 选项 / 分组；
 * - 字段值经 ConfigEditorViewModel[fieldKey] 读、setFieldValue(key, value) 写，
 *   写入走防抖自动保存（300ms），页面不持有副本。
 *
 * 依赖的单例：
 * - ConfigEditorViewModel  表单元数据、字段读写、即时保存
 * - ConfigListModel        导出配置（文件 / URL）
 * - NetworkPageViewModel   启停过渡态（用于整页禁用）
 * - AppState               错误提示、主目录路径
 * - FontHelper             小字体
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/* @brief 配置编辑器根布局：页签 + 底部操作栏 + 导出/清空对话框 */
ColumnLayout {
    id: root

    Layout.fillWidth: true
    Layout.fillHeight: true
    spacing: 0

    // 启动/停止过渡期间禁用整个编辑器，避免在异步收敛阶段修改配置
    enabled: !NetworkPageViewModel.currentInstanceBusy
    opacity: enabled ? 1.0 : 0.6
    Behavior on opacity { NumberAnimation { duration: 150 } }

    /* 当前是否有可操作的配置实例 */
    readonly property bool hasInstance: ConfigEditorViewModel.currentInstanceName !== ""

    /* 高级页签是否已被激活过：激活后保持实例，避免来回切页签重建整张表单 */
    property bool advancedTabCreated: false

    /* ================= 页面级动作 ================= */

    /* 导出为 URL：由 ConfigListModel 生成，成功后弹窗展示供复制 */
    function exportToUrl() {
        const url = ConfigListModel.exportConfigUrl(ConfigEditorViewModel.currentInstanceName)
        if (url === "")
            return
        exportUrlField.text = url
        exportUrlDialog.open()
    }

    /* 导出为文件：FileDialog 已保证路径，补全后缀后交给 ConfigListModel */
    function exportToFile(fileUrl) {
        let target = fileUrl
        if (!target.endsWith(".toml"))
            target += ".toml"
        ConfigListModel.exportConfigFile(ConfigEditorViewModel.currentInstanceName, target)
    }

    /* ================= 页签 ================= */

    SwbTabBar {
        id: tabBar

        Layout.fillWidth: true
        Layout.topMargin: SwbTheme.spaceSm
        Layout.leftMargin: SwbTheme.spaceLg
        Layout.rightMargin: SwbTheme.spaceLg
        variant: "line"

        onCurrentIndexChanged: {
            if (currentIndex === 1)
                root.advancedTabCreated = true
        }

        SwbTabButton {
            text: qsTr("基础设置")
            // 绑定页面根宽而非 tabBar.width：后者经 implicitWidth 依赖子项宽度，会形成绑定循环
            width: root.width / 2
        }
        SwbTabButton {
            text: qsTr("高级设置")
            width: root.width / 2
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: SwbTheme.spaceSm
        height: 1
        color: SwbTheme.border
    }

    /*
     * 内容区：两张表单合计上千个 QML 对象，打开编辑器就全部实例化会明显抬高内存占用，
     * 因此都用 Loader 延迟创建——基础页常驻，高级页在首次激活时才建。
     */
    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: tabBar.currentIndex

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: basicTabComponent
        }

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.advancedTabCreated
            sourceComponent: advancedTabComponent
        }
    }

    Component {
        id: basicTabComponent

        ConfigFormTab {
            tabKey: "basic"
            // 标题文案留在本文件：QML 翻译上下文是文件名，移走会让既有 .ts 条目失配
            heading: qsTr("基础设置")
            showInstanceName: true
        }
    }

    Component {
        id: advancedTabComponent

        ConfigFormTab {
            tabKey: "advanced"
            heading: qsTr("高级设置")
        }
    }

    /* ================= 底部操作栏 ================= */
    /* 配置即时保存，因此没有保存/取消按钮，只留导出与清空 */

    RowLayout {
        Layout.fillWidth: true
        Layout.margins: SwbTheme.spaceMd
        spacing: SwbTheme.spaceSm

        Item { Layout.fillWidth: true }

        SwbButton {
            text: qsTr("导出配置")
            enabled: root.hasInstance
            onClicked: exportChoiceDialog.open()
        }

        SwbButton {
            variant: "outline"
            text: qsTr("清空配置")
            enabled: root.hasInstance
            onClicked: resetConfirmDialog.open()
        }
    }

    /* 即时保存失败时提示用户：配置未能落库 */
    Connections {
        target: ConfigEditorViewModel

        function onErrorMessagesChanged() {
            const messages = ConfigEditorViewModel.errorMessages
            if (messages.length > 0)
                AppState.showError(messages[0])
        }
    }

    /* 页面销毁前刷写防抖窗口内尚未落库的修改，避免最后几秒的编辑丢失 */
    Component.onDestruction: ConfigEditorViewModel.flushAutoSave()

    /* ================= 对话框 ================= */

    /* 清空配置：把当前实例的全部网络设置恢复为默认值（不可恢复） */
    BinetDialog {
        id: resetConfirmDialog

        title: qsTr("清空配置")
        preferredWidth: 360
        standardButtons: Dialog.Yes | Dialog.No

        SwbLabel {
            width: parent ? parent.width : 320
            text: qsTr("将把当前实例「%1」的全部网络设置恢复为默认值。此操作不可恢复！\n\n是否继续？")
                .arg(ConfigEditorViewModel.displayName)
            wrapMode: Text.WordWrap
        }

        onAccepted: ConfigEditorViewModel.resetToDefaults()
    }

    /* 导出方式选择：文件 / URL 二选一 */
    BinetDialog {
        id: exportChoiceDialog

        title: qsTr("导出配置")
        preferredWidth: 420

        RowLayout {
            width: parent ? parent.width : 400
            spacing: SwbTheme.spaceSm

            SwbButton {
                Layout.fillWidth: true
                text: qsTr("导出为文件")
                onClicked: {
                    exportChoiceDialog.close()
                    exportFileDialog.open()
                }
            }

            SwbButton {
                Layout.fillWidth: true
                variant: "outline"
                text: qsTr("导出为 URL")
                onClicked: {
                    exportChoiceDialog.close()
                    root.exportToUrl()
                }
            }
        }
    }

    /* 导出 URL 展示：只读文本域 + 复制 */
    BinetDialog {
        id: exportUrlDialog

        title: qsTr("导出 URL")
        preferredWidth: 520

        ColumnLayout {
            width: parent ? parent.width : 480
            spacing: SwbTheme.spaceSm

            SwbLabel { text: qsTr("复制以下 URL 即可分享配置：") }

            SwbScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 100

                SwbTextArea {
                    id: exportUrlField
                    readOnly: true
                    wrapMode: TextEdit.WrapAnywhere
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: SwbTheme.spaceSm

                Item { Layout.fillWidth: true }

                SwbButton {
                    text: qsTr("复制")
                    onClicked: {
                        exportUrlField.selectAll()
                        exportUrlField.copy()
                    }
                }

                SwbButton {
                    variant: "outline"
                    text: qsTr("确定")
                    onClicked: exportUrlDialog.close()
                }
            }
        }
    }

    /* 导出为文件：默认落在用户主目录并以实例名命名 */
    FileDialog {
        id: exportFileDialog

        title: qsTr("导出配置")
        nameFilters: [qsTr("TOML 文件 (*.toml)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.SaveFile
        currentFile: AppState.homeDirectory + "/" + ConfigEditorViewModel.currentInstanceName + ".toml"

        onAccepted: root.exportToFile(selectedFile.toString())
    }
}
