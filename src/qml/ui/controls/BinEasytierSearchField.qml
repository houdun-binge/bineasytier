/*
 * BinEasytierSearchField v2 — 搜索框
 *
 * 内嵌放大镜图标 + 可清空按钮。
 */
import QtQuick
import QtQuick.Controls
import BinEasyTier

BinEasytierTextField {
    id: control

    leftPadding: 30
    rightPadding: clearVisible ? 28 : 12

    readonly property bool clearVisible: text.length > 0 && clearButton.enabled

    // 放大镜
    Canvas {
        x: 9
        y: (control.height - 14) / 2
        width: 12
        height: 12
        contextType: "2d"
        onPaint: {
            const ctx = getContext("2d")
            ctx.strokeStyle = BinEasytierTheme.faintForeground
            ctx.lineWidth = 1.5
            ctx.beginPath()
            ctx.arc(5, 5, 4.2, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(8.2, 8.2)
            ctx.lineTo(11.5, 11.5)
            ctx.stroke()
        }
    }

    // 清空按钮
    Item {
        id: clearButton
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 16
        height: 16
        visible: control.clearVisible

        Canvas {
            anchors.centerIn: parent
            width: 8
            height: 8
            contextType: "2d"
            onPaint: {
                const ctx = getContext("2d")
                ctx.strokeStyle = BinEasytierTheme.faintForeground
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(0, 0)
                ctx.lineTo(width, height)
                ctx.moveTo(width, 0)
                ctx.lineTo(0, height)
                ctx.stroke()
            }
        }

        MouseArea {
            anchors.fill: parent
            anchors.margins: -6
            cursorShape: Qt.PointingHandCursor
            onClicked: control.clear()
        }
    }
}
