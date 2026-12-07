/*
 * 二选一动作对话框
 *
 * 「导入：本地文件 / URL」「导出：文件 / URL」是同一个形状：一句标题、两个出口、
 * 选完关窗再进下一步。原先两处各写一份按钮组，连宽度和顺序都得对齐着改。
 *
 * 两种排布只靠 columns 切换，按钮定义只有一份：
 *   stacked: true  —— 竖排、等宽满行，用于带说明的选择（导入）
 *   stacked: false —— 横排并排，用于对等动作（导出）
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: root

    property string primaryText: ""
    property string secondaryText: ""

    /// true = 竖排满行；false = 横排并排
    property bool stacked: false

    /// 主按钮被选中（已先关闭本对话框）
    signal primaryChosen()
    /// 次按钮被选中（已先关闭本对话框）
    signal secondaryChosen()

    preferredWidth: root.stacked ? 360 : 420

    GridLayout {
        width: parent ? parent.width : root.preferredWidth - 48
        columns: root.stacked ? 1 : 2
        columnSpacing: BinEasytierTheme.spaceSm
        rowSpacing: BinEasytierTheme.spaceSm

        BinEasytierButton {
            Layout.fillWidth: true
            text: root.primaryText
            onClicked: {
                root.close()
                root.primaryChosen()
            }
        }

        BinEasytierButton {
            Layout.fillWidth: true
            variant: "outline"
            text: root.secondaryText
            onClicked: {
                root.close()
                root.secondaryChosen()
            }
        }
    }
}
