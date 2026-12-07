/*
 * 卡片分区标题
 *
 * 卡片顶部那一行小标题：14px 加粗，颜色默认取前景色，危险分区改传 destructive。
 * 全仓同类标题十余处，字号与字重各写一遍，加粗漏一次就看不出主次。
 *
 * 用法：
 *   BinEasytierSectionTitle { text: qsTr("行为设置") }
 *   BinEasytierSectionTitle { text: qsTr("危险操作"); textColor: BinEasytierTheme.destructive }
 */
import QtQuick
import BinEasyTier

BinEasytierLabel {
    font.pixelSize: 14
    font.bold: true
    color: BinEasytierTheme.foreground
}
