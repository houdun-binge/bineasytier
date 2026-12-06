/*
 * BinTextArea v2 — 多行输入
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

TextArea {
    id: control

    implicitWidth: 260
    implicitHeight: 96

    padding: 10
    color: BinTheme.foreground
    placeholderTextColor: BinTheme.faintForeground
    selectionColor: BinTheme.ring
    selectedTextColor: BinTheme.foreground
    font.pixelSize: BinTheme.fontSize
    wrapMode: TextArea.Wrap
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinTheme.radius
        color: BinTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinTheme.focusRing
                    : control.hovered ? BinTheme.strongBorder
                    : BinTheme.border

        Behavior on border.color { ColorAnimation { duration: BinTheme.durationFast } }
    }
}
