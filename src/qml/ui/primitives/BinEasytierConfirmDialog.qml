/*
 * 二次确认对话框
 *
 * 「删除节点 / 清空列表 / 撤销凭证」原本各自写了一份 BinEasytierDialog + 一个
 * BinEasytierLabel + Yes/No 按钮，差别只有一句提问和确认后调什么。收成一处后，
 * 提问走 question，动作走 confirmed()，按钮与宽度不再各写各的。
 *
 * 确认类动作默认落在「否」上：BinEasytierDialog 未指定 defaultButton，
 * 键盘回车不会误触发删除。
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: root

    /// 提问正文
    property string question: ""

    /// 正文宽度上限：窄窗口下跟着收窄，宽窗口下不被拉成一行长文
    property int questionWidth: 280

    /// 用户点了「是」
    signal confirmed()

    preferredWidth: 340
    standardButtons: Dialog.Yes | Dialog.No

    BinEasytierLabel {
        width: Math.min(root.questionWidth, parent ? parent.width : root.questionWidth)
        text: root.question
        color: BinEasytierTheme.foreground
        wrapMode: Text.WordWrap
    }

    onAccepted: root.confirmed()
}
