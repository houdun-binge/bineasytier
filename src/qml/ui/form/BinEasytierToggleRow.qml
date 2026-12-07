/*
 * 设置开关行
 *
 * 一行 = 左侧标题 + 右侧开关，下面跟一行小字说明。
 * 设置页里同样的结构有四份（开机自启 / 自动回连 / 隐藏服务节点 / 自动检查更新），
 * 说明文字的字号与颜色、以及「标题吃满剩余宽度」的写法都各写了一遍。
 *
 * 开关可用性经 switchEnabled 传入——不能直接复用 Item.enabled，
 * 那样整行（含标题）会一起变灰，而这里的语义只是「此刻不能改」。
 *
 * 绑定需要回滚时，调用方对 checked 重新赋 Qt.binding 即可：
 *   checked = Qt.binding(function() { return SettingsViewModel.autoStart })
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    /* 行标题 */
    property string label: ""
    /* 标题下方的补充说明，留空则不占位 */
    property string hint: ""

    /* 开关状态：双向，调用方直接绑定到 ViewModel 属性 */
    property alias checked: switchItem.checked
    /* 开关是否可操作（不影响标题与说明的显示） */
    property bool switchEnabled: true
    /* 开关本体，用于重建绑定或强制刷新 */
    readonly property alias control: switchItem

    /* 开关被用户切换后发出 */
    signal toggled(bool checked)

    Layout.fillWidth: true
    spacing: 2

    RowLayout {
        Layout.fillWidth: true

        BinEasytierLabel {
            Layout.fillWidth: true
            text: root.label
        }

        BinEasytierSwitch {
            id: switchItem
            enabled: root.switchEnabled
            onToggled: root.toggled(checked)
        }
    }

    BinEasytierLabel {
        Layout.fillWidth: true
        visible: root.hint !== ""
        text: root.hint
        font.pixelSize: 11
        color: BinEasytierTheme.mutedForeground
        wrapMode: Text.WordWrap
    }
}
