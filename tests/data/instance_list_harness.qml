/*
 * 实例列表冒烟测试的载体
 *
 * 列表行只有在 ConfigListModel 有数据时才实例化，因此 C++ 侧先建一条配置再加载本文件。
 * 行内含状态点、IP 文本、行内动作按钮与启停按钮，这些绑定此前没有任何运行时验证。
 */
import QtQuick
import BinEasyTier

Window {
    width: 320
    height: 600
    visible: false

    InstanceList {
        objectName: "instanceList"
        anchors.fill: parent
    }
}
