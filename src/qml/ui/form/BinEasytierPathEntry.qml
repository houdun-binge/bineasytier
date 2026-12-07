/*
 * 文件路径字段
 * 标签独占一行（路径较长，挤在定宽标签列里会被截断），下方是输入框 + 选择按钮。
 */
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    required property var field

    width: parent ? parent.width : 0
    spacing: BinEasytierTheme.spaceXs

    BinEasytierLabel {
        text: root.field.title
        visible: root.field.title !== ""
        Layout.topMargin: BinEasytierTheme.spaceXs
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: BinEasytierTheme.spaceSm

        BinEasytierTextField {
            Layout.fillWidth: true
            placeholderText: root.field.placeholder ?? ""
            text: ConfigEditorViewModel[root.field.key]
            onTextEdited: ConfigEditorViewModel.setFieldValue(root.field.key, text)
        }

        BinEasytierIconButton {
            source: "qrc:/icons/edit.svg"
            tint: BinEasytierTheme.mutedForeground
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
