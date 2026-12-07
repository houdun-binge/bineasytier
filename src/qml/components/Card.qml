/* @brief 卡片容器组件：基于 BinEasytierFrame 提供 shadcn 风格圆角面板、统一内边距与可选加粗标题 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

// 卡片容器：基于 BinEasytierFrame（Frame），提供圆角边框、统一内边距与可选加粗标题
// contentSpacing 属性名避免与 Qt 6.7+ Frame.spacing (FINAL) 冲突
/* @brief 卡片面板，标题（可选）与内容按 ColumnLayout 垂直排列 */
BinEasytierFrame {
    id: root

    /* 卡片标题：非空时在内容区顶部以粗体显示 */
    property string title: ""

    /* 密度档位：tight（14，列表行/内嵌小卡）/ base（16，常规卡）/ roomy（20，主面板） */
    property string density: "base"

    /* 档位对应的内边距 */
    readonly property int tierPadding: density === "tight" ? BinEasytierTheme.cardPaddingTight
                                      : density === "roomy" ? BinEasytierTheme.cardPaddingRoomy
                                      : BinEasytierTheme.cardPadding

    /* 内容间距：-1 表示跟随档位（tight 8 / base 12 / roomy 16），显式赋值优先 */
    property int contentSpacing: -1

    /* 实际生效的内容间距 */
    readonly property int effectiveSpacing: contentSpacing >= 0 ? contentSpacing
                                          : density === "tight" ? BinEasytierTheme.spaceSm
                                          : density === "roomy" ? BinEasytierTheme.spaceLg
                                          : BinEasytierTheme.spaceMd

    // 边框颜色，可由外部覆盖（如危险操作卡片使用红色边框）
    property color borderColor: BinEasytierTheme.border

    padding: root.tierPadding

    contentItem: ColumnLayout {
        spacing: root.effectiveSpacing

        // 加粗标题（显式 Font.Bold 覆盖 BinEasytierLabel 的 Medium weight 默认绑定）
        BinEasytierLabel {
            text: root.title
            visible: root.title !== ""
            font.weight: Font.Bold
            Layout.bottomMargin: BinEasytierTheme.spaceXs
        }
    }

    background: Item {
        // 柔和投影：两层低透明度圆角矩形模拟环境光衰减，
        // 不依赖 QtQuick.Effects（避免额外 Qt 插件部署依赖）
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            anchors.topMargin: 3
            radius: BinEasytierTheme.radius + 1
            color: BinEasytierTheme.withAlpha(BinEasytierTheme.shadow, BinEasytierTheme.darkMode ? 0.5 : 0.055)
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            anchors.topMargin: 5
            radius: BinEasytierTheme.radius + 3
            color: BinEasytierTheme.withAlpha(BinEasytierTheme.shadow, BinEasytierTheme.darkMode ? 0.35 : 0.03)
        }

        // 卡片主体
        Rectangle {
            anchors.fill: parent
            radius: BinEasytierTheme.radius
            color: BinEasytierTheme.popover
            border.color: root.borderColor
            border.width: 1
        }
    }
}
