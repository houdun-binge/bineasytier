/* @brief 应用颜色主题常量：集中管理所有硬编码颜色值，状态指示灯、按钮等特定场景通过具名常量引用 */
import QtQuick

// 应用颜色主题常量
// 集中管理所有硬编码颜色值，指示灯/按钮等特定场景通过具名常量引用
/* @brief 颜色常量容器，暴露状态色和通用色给其他 QML 组件 */
QtObject {
    // 状态指示灯色（奶油主题：降低饱和度，避免在暖底色上过于刺眼）
    readonly property color statusGreen:  "#4f9d69"
    readonly property color statusOrange: "#d08a3e"
    readonly property color statusRed:    "#c9553f"
    readonly property color statusBlue:   "#4a7fa5"

    // 通用颜色
    readonly property color textOnColor: "#ffffff"
}
