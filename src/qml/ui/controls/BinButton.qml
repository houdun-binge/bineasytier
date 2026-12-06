/*
 * BinButton v2 — 主按钮
 *
 * variant: "solid"(默认主色) | "outline" | "ghost" | "destructive" | "accent"
 * size: "sm" | "md"(默认) | "lg"
 * 视觉语言：悬停提亮、按下 0.97 缩放、焦点外圈 ring，全部 token 来自 BinTheme。
 */
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Controls.impl
import BinEasyTier

AbstractButton {
    id: control

    property string variant: "solid"
    property string size: "md"

    /* 文字/图标颜色覆盖：默认 transparent 时按 variant 推导 */
    property color textColor: "transparent"

    readonly property bool isSolid: variant === "solid" || variant === "default"
    readonly property bool isOutline: variant === "outline" || variant === "line"
    readonly property bool isGhost: variant === "ghost"
    readonly property bool isDestructive: variant === "destructive"
    readonly property bool isAccent: variant === "accent"

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: size === "sm" ? BinTheme.controlHeightSm
                 : size === "lg" ? BinTheme.controlHeightLg
                 : BinTheme.controlHeight

    leftPadding: size === "sm" ? 12 : 16
    rightPadding: size === "sm" ? 12 : 16
    spacing: BinTheme.spaceSm

    font.pixelSize: size === "sm" ? BinTheme.fontSizeSm : BinTheme.fontSize
    font.weight: BinTheme.fontWeight

    readonly property color bg: {
        if (!enabled) return BinTheme.darkMode ? "#0fffffff" : "#0d000000"
        if (isDestructive) return pressed ? BinTheme.destructiveBgHover : BinTheme.destructiveBg
        if (isOutline || isGhost) return hovered ? BinTheme.secondaryHover : "transparent"
        if (isAccent) return hovered ? BinTheme.accentHover : BinTheme.accent
        return hovered ? BinTheme.primaryHover : BinTheme.primary
    }

    /* variant 推导的前景色 */
    readonly property color variantFg: {
        if (!enabled) return BinTheme.faintForeground
        if (isDestructive) return BinTheme.destructive
        if (isOutline || isGhost) return BinTheme.foreground
        if (isAccent) return BinTheme.accentForeground
        return BinTheme.primaryForeground
    }

    /* 实际前景：textColor 显式赋值时优先（color 默认值 transparent，alpha 为 0） */
    readonly property color fg: textColor.a > 0 ? textColor : variantFg

    opacity: pressed && enabled ? 0.92 : 1.0
    scale: pressed && enabled ? 0.97 : 1.0

    Behavior on scale { NumberAnimation { duration: BinTheme.durationFast; easing.type: BinTheme.easing } }
    Behavior on opacity { NumberAnimation { duration: BinTheme.durationFast } }

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.fg
    }

    background: Rectangle {
        radius: BinTheme.radius
        color: control.bg
        border.width: control.isOutline && control.enabled ? 1 : 0
        border.color: BinTheme.strongBorder

        Behavior on color { ColorAnimation { duration: BinTheme.durationFast } }

        // 焦点外圈
        Rectangle {
            anchors.fill: parent
            anchors.margins: -BinTheme.focusRingWidth
            radius: parent.radius + BinTheme.focusRingWidth
            color: "transparent"
            border.width: control.visualFocus ? BinTheme.focusRingWidth : 0
            border.color: BinTheme.focusRing
            opacity: 0.45
        }
    }
}
