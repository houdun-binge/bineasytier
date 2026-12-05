/*
 * BinetButton v2 — 主按钮
 *
 * variant: "solid"(默认主色) | "outline" | "ghost" | "destructive" | "accent"
 * size: "sm" | "md"(默认) | "lg"
 * 视觉语言：悬停提亮、按下 0.97 缩放、焦点外圈 ring，全部 token 来自 BinetTheme。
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
    implicitHeight: size === "sm" ? BinetTheme.controlHeightSm
                 : size === "lg" ? BinetTheme.controlHeightLg
                 : BinetTheme.controlHeight

    leftPadding: size === "sm" ? 12 : 16
    rightPadding: size === "sm" ? 12 : 16
    spacing: BinetTheme.spaceSm

    font.pixelSize: size === "sm" ? BinetTheme.fontSizeSm : BinetTheme.fontSize
    font.weight: BinetTheme.fontWeight

    readonly property color bg: {
        if (!enabled) return BinetTheme.darkMode ? "#ffffff0f" : "#0000000d"
        if (isDestructive) return pressed ? BinetTheme.destructiveBgHover : BinetTheme.destructiveBg
        if (isOutline || isGhost) return hovered ? BinetTheme.secondaryHover : "transparent"
        if (isAccent) return hovered ? BinetTheme.accentHover : BinetTheme.accent
        return hovered ? BinetTheme.primaryHover : BinetTheme.primary
    }

    /* variant 推导的前景色 */
    readonly property color variantFg: {
        if (!enabled) return BinetTheme.faintForeground
        if (isDestructive) return BinetTheme.destructive
        if (isOutline || isGhost) return BinetTheme.foreground
        if (isAccent) return BinetTheme.accentForeground
        return BinetTheme.primaryForeground
    }

    /* 实际前景：textColor 显式赋值时优先（color 默认值 transparent，alpha 为 0） */
    readonly property color fg: textColor.a > 0 ? textColor : variantFg

    opacity: pressed && enabled ? 0.92 : 1.0
    scale: pressed && enabled ? 0.97 : 1.0

    Behavior on scale { NumberAnimation { duration: BinetTheme.durationFast; easing.type: BinetTheme.easing } }
    Behavior on opacity { NumberAnimation { duration: BinetTheme.durationFast } }

    contentItem: IconLabel {
        spacing: control.spacing
        icon: control.icon
        text: control.text
        font: control.font
        color: control.fg
    }

    background: Rectangle {
        radius: BinetTheme.radius
        color: control.bg
        border.width: control.isOutline && control.enabled ? 1 : 0
        border.color: BinetTheme.strongBorder

        Behavior on color { ColorAnimation { duration: BinetTheme.durationFast } }

        // 焦点外圈
        Rectangle {
            anchors.fill: parent
            anchors.margins: -BinetTheme.focusRingWidth
            radius: parent.radius + BinetTheme.focusRingWidth
            color: "transparent"
            border.width: control.visualFocus ? BinetTheme.focusRingWidth : 0
            border.color: BinetTheme.focusRing
            opacity: 0.45
        }
    }
}
