/*
 * 开关布局诊断载体：1:1 复刻 NetworkPage 详情视图容器链
 *   RowLayout(左列表 248) → 卡片 Rectangle(margins 16) → Loader(margins 1)
 *   → NetworkRuningStatus（真实页面，节点数据由 C++ 注入）
 * 窗口宽度由测试侧调整，用于复现标题行在窄宽度下的溢出行为。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Window {
    id: win

    width: 1180
    height: 780
    visible: true
    color: BinEasytierTheme.background

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // 左侧实例列表占位（宽度同 InstanceList 的 Layout.preferredWidth）
        Rectangle {
            Layout.preferredWidth: 248
            Layout.fillHeight: true
            color: BinEasytierTheme.sidebar
        }

        // 右侧内容卡片（NetworkPage.qml 详情视图原样）
        Rectangle {
            id: contentCard

            objectName: "contentCard"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: BinEasytierTheme.spaceLg
            radius: BinEasytierTheme.radius
            color: BinEasytierTheme.popover
            border.width: 1
            border.color: BinEasytierTheme.border

            // Loader margins 1
            Item {
                anchors.fill: parent
                anchors.margins: 1

                NetworkRuningStatus {
                    objectName: "runtimeStatus"
                    anchors.fill: parent
                }
            }
        }
    }
}
