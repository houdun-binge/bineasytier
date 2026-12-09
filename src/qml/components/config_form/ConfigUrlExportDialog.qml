/*
 * 配置 URL 导出展示对话框
 *
 * 只读文本域展示生成的分享 URL，附复制按钮与二维码。
 * URL 由调用方生成后经 openWith() 传入，本组件不关心生成过程。
 * 二维码走 image://qr/ 图像源（QrCodeImageProvider），超长 URL 显示降级提示。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: dialog

    title: qsTr("导出 URL")
    preferredWidth: 520

    BinEasytierClipboard { id: clipboard }

    /* 填入 URL 并打开 */
    function openWith(url) {
        exportUrlField.text = url
        dialog.open()
    }

    ColumnLayout {
        width: parent ? parent.width : 480
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel { text: qsTr("复制以下 URL 即可分享配置：") }

        BinEasytierScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 100

            BinEasytierTextArea {
                id: exportUrlField
                readOnly: true
                wrapMode: TextEdit.WrapAnywhere
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: BinEasytierTheme.spaceSm

            Item { Layout.fillWidth: true }

            BinEasytierButton {
                text: qsTr("复制")
                onClicked: clipboard.copy(exportUrlField.text)
            }

            BinEasytierButton {
                variant: "outline"
                text: qsTr("确定")
                onClicked: dialog.close()
            }
        }

        BinEasytierLabel {
            text: qsTr("或用其它设备的「导入配置」扫码获取：")
        }

        // 二维码：固定尺寸占位，避免加载/失败时布局跳动。
        // 图像本体是纯白底黑码（扫码对比度与主题无关），外层不再加边框底色
        Item {
            id: qrSlot
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 208
            Layout.preferredHeight: 208

            Image {
                id: qrImage
                objectName: "qrImage"
                anchors.centerIn: parent
                // bin:// 内含 ':' '/'，必须 percent-encode 再拼进 source，
                // 否则 QUrl 的 path 解析会产生歧义
                source: exportUrlField.text !== ""
                        ? "image://qr/" + encodeURIComponent(exportUrlField.text)
                        : ""
                sourceSize: Qt.size(192, 192)
                fillMode: Image.PreserveAspectFit
            }

            BinEasytierLabel {
                width: qrSlot.width
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: qrImage.status === Image.Error
                text: qsTr("URL 过长，无法生成二维码，请使用复制分享")
            }
        }
    }
}
