/*
 * 剪贴板写入
 *
 * QML 没有直接的剪贴板 API，惯用做法是塞一个隐藏的 TextInput 再调用 copy()。
 * 这段样板（隐藏输入框 + 选中 + 复制）在实例列表与运行状态页各写了一遍，
 * 收进一个不可见组件，调用方只写 clipboard.copy(text)。
 */
import QtQuick
import BinEasyTier

Item {
    id: root

    visible: false
    width: 0
    height: 0

    /* 把文本写入系统剪贴板 */
    function copy(text) {
        helper.text = text
        helper.selectAll()
        helper.copy()
    }

    TextInput {
        id: helper
        visible: false
        width: 0
        height: 0
    }
}
