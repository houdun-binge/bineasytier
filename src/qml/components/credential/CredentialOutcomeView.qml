/*
 * 凭证操作结果视图
 *
 * 三种收尾共用一屏：签发成功（带密钥，需人工保管）/ 更新或撤销成功（仅文案）/
 * 失败。差别只在配色与底部按钮，因此由 failed 与 secret 两个派生量决定，
 * 不再为每种结果各写一份界面。
 *
 * 密钥只在签发成功的那一刻展示一次，组件不缓存到任何可复用的地方。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier
import SwbControls

ColumnLayout {
    id: root

    /// 失败态：标题与强调色转红
    property bool failed: false
    property string title: ""
    property string text: ""
    /// 非空表示本次签发了新密钥
    property string credentialId: ""
    property string secret: ""
    property string expiryText: ""

    signal closeRequested()
    signal backRequested()

    readonly property bool issued: root.secret !== ""

    spacing: SwbTheme.spaceSm

    Theme { id: palette }

    BinetClipboard { id: clipboard }

    /* 签发成功：密钥区（仅本次展示） */
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.issued
        spacing: SwbTheme.spaceSm

        SwbLabel {
            Layout.fillWidth: true
            text: qsTr("关闭本页面后密钥将不再显示，请妥善保管")
            font.bold: true
            color: palette.statusRed
            wrapMode: Text.WordWrap
        }

        SwbLabel {
            Layout.fillWidth: true
            text: qsTr("临时凭证生成成功，复制密钥分发给其他节点即可临时加入网络：")
            color: SwbTheme.foreground
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.credentialId !== ""

            SwbLabel {
                text: qsTr("凭证 ID")
                color: SwbTheme.mutedForeground
            }
            SwbLabel {
                Layout.fillWidth: true
                text: root.credentialId
                font.family: "monospace"
                color: SwbTheme.foreground
                elide: Text.ElideMiddle
            }
        }

        BinetFormRow {
            Layout.fillWidth: true
            label: qsTr("密钥")

            SwbTextField {
                Layout.fillWidth: true
                text: root.secret
                readOnly: true
                selectByMouse: true
                font.family: "monospace"
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbButton {
                text: qsTr("复制密钥")
                onClicked: {
                    clipboard.copy(root.secret)
                    copyHint.visible = true
                    copyHintTimer.restart()
                }
            }

            SwbLabel {
                id: copyHint

                visible: false
                text: qsTr("已复制到剪贴板")
                color: palette.statusGreen
                font: FontHelper.smallFont
            }

            Timer {
                id: copyHintTimer
                interval: 2000
                onTriggered: copyHint.visible = false
            }

            Item { Layout.fillWidth: true }

            SwbLabel {
                text: qsTr("过期时间：%1").arg(root.expiryText)
                font: FontHelper.smallFont
                color: SwbTheme.mutedForeground
            }
        }
    }

    /* 无密钥的结果：更新、撤销，或失败原因 */
    SwbLabel {
        Layout.fillWidth: true
        visible: !root.issued
        text: root.title
        font.bold: true
        color: root.failed ? palette.statusRed : palette.statusGreen
    }

    SwbLabel {
        Layout.fillWidth: true
        visible: !root.issued
        text: root.text
        color: SwbTheme.foreground
        wrapMode: Text.WordWrap
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: SwbTheme.spaceSm

        Item { Layout.fillWidth: true }

        SwbButton {
            variant: root.failed ? "outline" : "default"
            text: root.failed ? qsTr("返回") : qsTr("完成")
            onClicked: root.failed ? root.backRequested() : root.closeRequested()
        }
    }
}
