/* @brief 代理子网列表字段渲染器：包装 ProxyNetworkListItem，allow 协议缺省时回退为 tcp/udp/icmp */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

/*
 * 代理子网列表渲染器
 *
 * 只做三件事：把 ViewModel 的 proxyNetworks 交给编辑器、把编辑器的变更写回、显示字段标题。
 * allow 的表示转换（数组 <-> 逗号字符串、缺省回退全选）由 ProxyNetworkListItem 的
 * loadRows / collectRows 负责，渲染器不再关心存储格式。
 */
/* @brief 代理子网列表渲染器根布局 */
ColumnLayout {
    id: root

    /* 字段元数据（key 固定为 proxyNetworks） */
    required property var field

    width: parent ? parent.width : 0

    /* ViewModel 侧当前值（NOTIFY 驱动：内容真变了才回调，写回相同内容不会自激） */
    property var values: ConfigEditorViewModel[root.field.key]
    onValuesChanged: proxyList.loadRows(root.values || [])

    SwbLabel {
        text: root.field.title
        font.bold: true
        visible: root.field.title !== ""
        Layout.topMargin: 4
    }

    ProxyNetworkListItem {
        id: proxyList
        Layout.fillWidth: true
        onChanged: ConfigEditorViewModel.setFieldValue(root.field.key, proxyList.collectRows())
        onDuplicateDetected: function(msg) { AppState.showError(msg) }
    }
}
