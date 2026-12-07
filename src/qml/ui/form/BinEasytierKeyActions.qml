/*
 * 密钥操作行
 *
 * 安全模式下的两个动作：随机生成私钥、由私钥推导并展示公钥。
 * 公钥不落库，只在需要分享时临时算出来展示，因此对话框是这条动作行的内部细节。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

ColumnLayout {
    id: root

    required property var field

    width: parent ? parent.width : 0
    spacing: BinEasytierTheme.spaceSm
    Layout.topMargin: BinEasytierTheme.spaceXs

    RowLayout {
        Layout.fillWidth: true
        spacing: BinEasytierTheme.spaceSm

        BinEasytierButton {
            text: qsTr("随机生成")
            onClicked: {
                if (!ConfigEditorViewModel.generateRandomPrivateKey())
                    AppState.showError(qsTr("随机私钥生成失败"))
            }
        }

        BinEasytierButton {
            variant: "outline"
            text: qsTr("显示公钥")
            onClicked: root.showPublicKey()
        }
    }

    BinEasytierDialog {
        id: publicKeyDialog

        title: qsTr("本地公钥")
        preferredWidth: 520

        ColumnLayout {
            width: parent ? parent.width : 480
            spacing: BinEasytierTheme.spaceSm

            BinEasytierLabel {
                text: qsTr("复制以下公钥即可分享给其他节点：")
            }

            BinEasytierTextField {
                id: publicKeyField
                readOnly: true
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: BinEasytierTheme.spaceSm

                Item { Layout.fillWidth: true }

                BinEasytierButton {
                    text: qsTr("复制")
                    onClicked: {
                        publicKeyField.selectAll()
                        publicKeyField.copy()
                    }
                }

                BinEasytierButton {
                    variant: "outline"
                    text: qsTr("确定")
                    onClicked: publicKeyDialog.close()
                }
            }
        }
    }

    /* 由当前私钥推导公钥，失败时提示而不是弹一个空对话框 */
    function showPublicKey() {
        const pub = ConfigEditorViewModel.derivePublicKey()
        if (pub === "") {
            AppState.showError(qsTr("私钥为空或无效，请先输入或随机生成私钥"))
            return
        }
        publicKeyField.text = pub
        publicKeyDialog.open()
    }
}
