/* @brief 服务器列表字段渲染器：把 servers 字段接到 ServerListItem，并附带「从收藏导入」入口 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/*
 * 服务器列表渲染器
 *
 * 只做三件事：把 ViewModel 的 servers 交给编辑器、把编辑器的变更写回、挂导入入口。
 * 行结构与去重都归 ServerListItem 管（loadRows / appendRows / collectRows），
 * 渲染器不再直接摸 ListModel，行格式改一处即可。
 */
ColumnLayout {
    id: root

    /* 字段元数据（key 固定为 servers） */
    required property var field

    width: parent ? parent.width : 0

    /* ViewModel 侧当前值（NOTIFY 驱动：内容真变了才回调，写回相同内容不会自激） */
    property var values: ConfigEditorViewModel[root.field.key]
    onValuesChanged: serverList.loadRows(root.values || [])

    ServerListItem {
        id: serverList

        Layout.fillWidth: true
        onChanged: ConfigEditorViewModel.setFieldValue(root.field.key, serverList.collectRows())
        onDuplicateDetected: function(msg) { AppState.showError(msg) }
    }

    // 从已收藏的服务器节点中导入
    SwbButton {
        text: qsTr("从收藏导入")
        variant: "ghost"
        size: "sm"
        textColor: appTheme.statusGreen
        Layout.fillWidth: true
        onClicked: importNodesDialog.open()
    }

    // 主题状态色（导入按钮文字）
    Theme { id: appTheme }

    ImportNodesDialog {
        id: importNodesDialog
        // 已存在的 uri 由编辑器自行跳过，导入后经 changed() 统一写回
        onNodesSelected: function(nodes) { serverList.appendRows(nodes) }
    }
}
