/*
 * BinEasytierComboBox v2 — 下拉选择
 *
 * 弹层 popover：圆角、描边、elevation 阴影感（用双层边框近似），
 * 选中项带主色高亮条。
 */
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Controls.impl
import BinEasyTier

ComboBox {
    id: control

    implicitWidth: 180
    implicitHeight: BinEasytierTheme.controlHeight

    font.pixelSize: BinEasytierTheme.fontSize

    // 自绘内容颜色
    contentItem: Text {
        leftPadding: control.editable ? 0 : 12
        rightPadding: 12
        text: control.displayText
        font: control.font
        color: BinEasytierTheme.foreground
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        renderType: Text.NativeRendering
    }

    indicator: Canvas {
        x: control.width - width - 12
        y: (control.height - height) / 2
        width: 10
        height: 6
        rotation: control.popup.visible ? 180 : 0
        contextType: "2d"
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = BinEasytierTheme.mutedForeground
            ctx.lineWidth = 1.5
            ctx.beginPath()
            ctx.moveTo(0.5, 0.5)
            ctx.lineTo(width / 2, height - 0.5)
            ctx.lineTo(width - 0.5, 0.5)
            ctx.stroke()
        }
        Behavior on rotation { NumberAnimation { duration: BinEasytierTheme.durationFast } }
    }

    background: Rectangle {
        radius: BinEasytierTheme.radius
        color: BinEasytierTheme.surface
        border.width: control.popup.visible ? 1.5 : control.hovered ? 1.5 : 1
        border.color: control.popup.visible ? BinEasytierTheme.focusRing
                    : control.hovered ? BinEasytierTheme.strongBorder
                    : BinEasytierTheme.border

        Behavior on border.color { ColorAnimation { duration: BinEasytierTheme.durationFast } }
    }

    delegate: ItemDelegate {
        id: delegateItem

        required property var model
        required property int index

        width: control.width
        height: BinEasytierTheme.controlHeightSm + 4
        leftPadding: 12
        highlighted: control.highlightedIndex === index

        contentItem: Text {
            text: control.textRole ? delegateItem.model[control.textRole] : delegateItem.model.modelData
            font: control.font
            color: BinEasytierTheme.foreground
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            renderType: Text.NativeRendering
        }

        // 选中态左侧高亮条
        Rectangle {
            visible: control.currentIndex === delegateItem.index
            x: 0
            width: 3
            height: parent.height
            color: BinEasytierTheme.primary
            radius: 2
        }

        background: Rectangle {
            radius: BinEasytierTheme.radiusSm
            color: delegateItem.highlighted ? BinEasytierTheme.surfaceHover : "transparent"
        }
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        padding: 4
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 320)

        background: Rectangle {
            radius: BinEasytierTheme.radius
            color: BinEasytierTheme.popover
            border.width: 1
            border.color: BinEasytierTheme.border
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
