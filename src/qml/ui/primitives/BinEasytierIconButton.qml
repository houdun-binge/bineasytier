/*
 * 图标按钮（v2）
 *
 * 固定方形命中区，图标按 tint 着色。tint 全透明时保留 SVG 原色，
 * 便于直接用彩色图标资源。
 *
 * 与普通按钮的区别：
 *   - dimension 是命中区边长（含内边距），glyph 是图标边长，两者独立控制，
 *     避免"图标改大导致按钮跟着变宽"这类连锁调整
 *   - 不带文字，也不参与 checked 态，纯动作触发器
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import BinEasyTier

AbstractButton {
    id: root

    /* 图标资源（建议用 qrc 下的 svg） */
    property url source: ""

    /* 图标着色；alpha 为 0 时保留 SVG 原色 */
    property color tint: "transparent"

    /* 图标边长 */
    property int glyph: 18

    /* 命中区边长 */
    property int dimension: 32

    padding: 0
    implicitWidth: root.dimension
    implicitHeight: root.dimension
    hoverEnabled: enabled

    opacity: enabled ? 1.0 : 0.4

    contentItem: Item {
        implicitWidth: root.glyph
        implicitHeight: root.glyph

        IconImage {
            id: iconImage
            anchors.centerIn: parent
            width: root.glyph
            height: root.glyph
            source: root.source
            color: root.tint.a > 0 ? root.tint : "#00000000"
            visible: root.source.toString().length > 0
        }

        // 悬停浮起底色由 background 承担；按下轻微缩放
        scale: root.pressed && root.enabled ? 0.9 : 1.0
        Behavior on scale { NumberAnimation { duration: BinEasytierTheme.durationFast; easing.type: BinEasytierTheme.easing } }
    }

    background: Rectangle {
        radius: BinEasytierTheme.radiusSm
        color: root.hovered ? BinEasytierTheme.surfaceHover : "transparent"

        Behavior on color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }
}
