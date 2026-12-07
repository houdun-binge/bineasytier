/*
 * 表单行骨架
 *
 * 一行 = 左侧标签 + 右侧内容。标签宽度只在这里定义一次，各控件不再各自硬编码，
 * 避免出现「改了标签宽度但只改了一处」导致输入框左缘参差。
 *
 * 两种标签形态：
 *   labelMode: "column"  —— 标签定宽（默认），用于输入框/下拉/数值等需要左缘对齐的行
 *   labelMode: "stretch" —— 标签占满剩余宽度，控件贴右，用于开关这类单控件行
 *
 * 用法：本组件自身即 RowLayout，直接把控件写成子项即可，标签会自动排在最前。
 *   BinEasytierFormRow {
 *       label: "网络名称"
 *       BinEasytierTextField { Layout.fillWidth: true }
 *   }
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

RowLayout {
    id: root

    /* 定宽标签列的宽度：所有 labelMode === "column" 的行共用此值 */
    readonly property int labelColumnWidth: 140

    /* 行标题；为空时标签列不占位，内容独占整行 */
    property string label: ""

    /* 标签形态，见文件头说明 */
    property string labelMode: "column"

    readonly property bool _hasLabel: root.label !== ""
    readonly property bool _isColumn: root.labelMode === "column"

    width: parent ? parent.width : 0
    spacing: BinEasytierTheme.spaceSm

    BinEasytierLabel {
        text: root.label
        visible: root._hasLabel
        elide: Text.ElideRight

        // column 形态三向钉死同宽；stretch 形态吃掉剩余空间，控件靠右
        Layout.fillWidth: !root._isColumn
        Layout.preferredWidth: root._isColumn ? root.labelColumnWidth : -1
        Layout.minimumWidth: root._isColumn ? root.labelColumnWidth : 0
        Layout.maximumWidth: root._isColumn ? root.labelColumnWidth : Number.POSITIVE_INFINITY
    }
}
