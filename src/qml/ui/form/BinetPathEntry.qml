/*
 * 文件路径字段
 * 标签独占一行（路径较长，挤在定宽标签列里会被截断），下方是输入框 + 选择按钮。
 */
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import BinEasyTier
import SwbControls

ColumnLayout {
    id: root

    required property var field

    width: parent ? parent.width : 0
    spacing: SwbTheme.spaceXs

    SwbLabel {
        text: root.field.title
        visible: root.field.title !== ""
        Layout.topMargin: SwbTheme.spaceXs
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: SwbTheme.spaceSm

        SwbTextField {
            Layout.fillWidth: true
            placeholderText: root.field.placeholder ?? ""
            text: ConfigEditorViewModel[root.field.key]
            onTextEdited: ConfigEditorViewModel.setFieldValue(root.field.key, text)
        }

        BinetIconButton {
            source: "qrc:/icons/edit.svg"
            tint: SwbTheme.mutedForeground
            onClicked: picker.open()
        }
    }

    FileDialog {
        id: picker

        title: qsTr("选择临时密钥文件")
        nameFilters: [qsTr("JSON 文件 (*.json)"), qsTr("所有文件 (*)")]
        fileMode: FileDialog.OpenFile

        onAccepted: {
            const local = ConfigEditorViewModel.toLocalFilePath(selectedFile.toString())
            if (local !== "")
                ConfigEditorViewModel.setFieldValue(root.field.key, local)
        }
    }
}
