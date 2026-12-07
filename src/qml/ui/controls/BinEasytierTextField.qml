/*
 * BinEasytierTextField v2 — 单行输入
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
    implicitHeight: BinEasytierTheme.controlHeight

    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0

    color: BinEasytierTheme.foreground
    placeholderTextColor: BinEasytierTheme.faintForeground
    selectionColor: BinEasytierTheme.ring
    selectedTextColor: BinEasytierTheme.foreground
    font.pixelSize: BinEasytierTheme.fontSize
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.surface
        border.width: control.activeFocus || control.error ? 1.5 : 1
        border.color: control.error ? BinEasytierTheme.destructive
                    : control.activeFocus ? BinEasytierTheme.focusRing
                    : control.hovered ? BinEasytierTheme.strongBorder
                    : BinEasytierTheme.border

        Behavior on border.color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }
}
