/*
 * 列表行内动作按钮
 *
 * 行内图标按钮在本项目里有一套固定外观：静息半透明弱前景色，鼠标划到行上才
 * 提亮成各自的语义色（编辑为主色、删除为危险色），并挂一条提示气泡。
 * 这套「tint / opacity / Behavior / ToolTip」四件套原先在每个行操作上重写一遍。
 *
 * 使用方只需给 source、tooltip、activeTint，并把所在行的悬浮态传进 rowHovered：
 *   BinEasytierRowAction {
 *       source: "qrc:/icons/edit.svg"
 *       tooltip: qsTr("编辑")
 *       rowHovered: rowHover.hovered
 *       onClicked: ...
 *   }
 *
 * 尺寸、着色细节、气泡定位全部沿用 BinEasytierIconButton / BinEasytierToolTip，不再各处重复。
 */
import QtQuick
import BinEasyTier

BinEasytierIconButton {
    id: root

    /* 提示气泡文案；为空则不弹气泡 */
    property string tooltip: ""

    /* 所在行当前是否被悬浮 */
    property bool rowHovered: false

    /* 悬浮时的着色，静息态统一用弱前景色 */
    property color activeTint: BinEasytierTheme.foreground

    tint: root.rowHovered ? root.activeTint : BinEasytierTheme.mutedForeground
    opacity: root.rowHovered ? 1.0 : 0.6

    Behavior on opacity {
        NumberAnimation { duration: BinEasytierTheme.animationDuration }
    }

    BinEasytierToolTip {
        text: root.tooltip
        visible: root.hovered && root.tooltip !== ""
    }
}
