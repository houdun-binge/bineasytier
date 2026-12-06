/*
 * BinetTextField v2 — 单行输入
 *
 * 悬停描边 + 聚焦 ring + 圆角；错误态 error:true 显示红色描边。
 * 右侧可放自定义后缀内容（suffixItem）。
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

TextField {
    id: control

    property bool error: false

    implicitWidth: 220
    implicitHeight: BinetTheme.controlHeight

    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0

    color: BinetTheme.foreground
    placeholderTextColor: BinetTheme.faintForeground
    selectionColor: BinetTheme.ring
    selectedTextColor: BinetTheme.foreground
    font.pixelSize: BinetTheme.fontSize
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinetTheme.radius
        color: BinetTheme.surface
        border.width: control.activeFocus || control.error ? 1.5 : 1
        border.color: control.error ? BinetTheme.destructive
                    : control.activeFocus ? BinetTheme.focusRing
                    : control.hovered ? BinetTheme.strongBorder
                    : BinetTheme.border

        Behavior on border.color { ColorAnimation { duration: BinetTheme.durationFast } }
    }
}
