/*
 * BinEasytierToolTip v2 — 气泡提示
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import BinEasyTier

T.ToolTip {
    id: control

    leftPadding: 10
    rightPadding: 10
    topPadding: 6
    bottomPadding: 6
    timeout: 2500

    font.pixelSize: BinEasytierTheme.fontSizeSm

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.darkMode ? "#2a313c" : "#25282e"
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: BinEasytierTheme.darkMode ? "#e6e9ee" : "#f2f4f7"
        wrapMode: Text.WordWrap
        renderType: Text.NativeRendering
    }
}
