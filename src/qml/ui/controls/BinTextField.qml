/*
 * BinTextField v2 — 单行输入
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
    implicitHeight: BinTheme.controlHeight

    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0

    color: BinTheme.foreground
    placeholderTextColor: BinTheme.faintForeground
    selectionColor: BinTheme.ring
    selectedTextColor: BinTheme.foreground
    font.pixelSize: BinTheme.fontSize
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinTheme.radius
        color: BinTheme.surface
        border.width: control.activeFocus || control.error ? 1.5 : 1
        border.color: control.error ? BinTheme.destructive
                    : control.activeFocus ? BinTheme.focusRing
                    : control.hovered ? BinTheme.strongBorder
                    : BinTheme.border

        Behavior on border.color { ColorAnimation { duration: BinTheme.durationFast } }
    }
}
