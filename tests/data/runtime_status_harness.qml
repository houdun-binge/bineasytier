/*
 * 运行状态页冒烟测试的载体
 *
 * 直接实例化页面：节点数据由 C++ 侧注入模型，所以不经过 PageContainer。
 */
import QtQuick
import BinEasyTier

Window {
    width: 900
    height: 700
    visible: false

    NetworkRuningStatus {
        objectName: "runtimeStatus"
        anchors.fill: parent
    }
}
