/*
 * 剪贴板配置导入确认框
 *
 * ClipboardConfigWatcher 在剪贴板里发现有效的 bin:// 分享链接时弹出。
 * 用户可选「导入并启动 / 仅导入」；Esc、右上角 × 或点击遮罩外都算忽略。
 *
 * 任何关闭路径都必须回填 watcher（accept 或 decline），否则防重入标记
 * 一直挂着，后续窗口激活不会再弹新的询问。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: root

    /// 待导入的分享链接；空串表示没有待处理的询问
    property string pendingUrl: ""
    /// 链接里解出的网络名（可能为空）
    property string networkName: ""

    title: qsTr("检测到配置分享链接")
    preferredWidth: 440

    /** @brief watcher 发出询问后的统一入口 */
    function present(url, name) {
        pendingUrl = url
        networkName = name
        open()
    }

    ColumnLayout {
        width: parent ? parent.width : 400
        spacing: BinEasytierTheme.spaceSm

        BinEasytierLabel {
            Layout.fillWidth: true
            text: root.networkName.length > 0
                  ? qsTr("剪贴板中发现了网络「%1」的配置分享链接。").arg(root.networkName)
                  : qsTr("剪贴板中发现了一份配置分享链接。")
            wrapMode: Text.WordWrap
        }

        BinEasytierLabel {
            Layout.fillWidth: true
            text: qsTr("导入后会创建新的配置实例，是否继续？")
            wrapMode: Text.WordWrap
            color: BinEasytierTheme.mutedForeground
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: BinEasytierTheme.spaceMd
            spacing: BinEasytierTheme.spaceSm

            BinEasytierButton {
                Layout.fillWidth: true
                text: qsTr("导入并启动")
                onClicked: {
                    const url = root.pendingUrl
                    // 先清 pendingUrl：close() 触发 onClosed 时不再按「忽略」回填
                    root.pendingUrl = ""
                    ClipboardConfigWatcher.acceptImportAndStart(url)
                    root.close()
                }
            }

            BinEasytierButton {
                Layout.fillWidth: true
                variant: "outline"
                text: qsTr("仅导入")
                onClicked: {
                    const url = root.pendingUrl
                    root.pendingUrl = ""
                    ClipboardConfigWatcher.acceptImport(url)
                    root.close()
                }
            }

            BinEasytierButton {
                Layout.fillWidth: true
                variant: "outline"
                text: qsTr("忽略")
                onClicked: root.reject()
            }
        }
    }

    // 关闭兜底：Esc / × / 点遮罩外走这里，一律按「忽略」记账
    onClosed: {
        if (pendingUrl.length > 0) {
            ClipboardConfigWatcher.declineImport(pendingUrl)
            pendingUrl = ""
        }
    }
}
