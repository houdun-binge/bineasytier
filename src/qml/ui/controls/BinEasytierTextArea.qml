/*
 * BinEasytierTextArea v2 — 多行输入
 */
import QtQuick
import QtQuick.Controls.Basic
import BinEasyTier

TextArea {
    id: control

    implicitWidth: 260
    implicitHeight: 96

    padding: 10
    color: BinEasytierTheme.foreground
    placeholderTextColor: BinEasytierTheme.faintForeground
    selectionColor: BinEasytierTheme.ring
    selectedTextColor: BinEasytierTheme.foreground
    font.pixelSize: BinEasytierTheme.fontSize
    wrapMode: TextArea.Wrap
    renderType: Text.NativeRendering

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.surface
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? BinEasytierTheme.focusRing
                    : control.hovered ? BinEasytierTheme.strongBorder
                    : BinEasytierTheme.border

        Behavior on border.color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }
}
