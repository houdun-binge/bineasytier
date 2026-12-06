/*
 * BinetTextArea v2 — 多行输入
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

TextArea {
    id: control

    implicitWidth: 260
    implicitHeight: 96

    padding: 10
    color: BinetTheme.foreground
    placeholderTextColor: BinetTheme.faintForeground
    selectionColor: BinetTheme.ring
    selectedTextColor: BinetTheme.foreground
    font.pixelSize: BinetTheme.fontSize
    wrapMode: TextArea.Wrap
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinetTheme.radius
        color: BinetTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinetTheme.focusRing
                    : control.hovered ? BinetTheme.strongBorder
                    : BinetTheme.border

        Behavior on border.color { ColorAnimation { duration: BinetTheme.durationFast } }
    }
}
