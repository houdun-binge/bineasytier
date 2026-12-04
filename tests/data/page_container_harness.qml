/*
 * 页面容器冒烟测试的载体
 *
 * 只有一个 PageContainer：四个页面各自懒加载，靠 currentIndex 切换。
 * 页面内容需要 ViewModel 单例，因此由 C++ 侧先完成 AppServices 装配与注册。
 */
import QtQuick
import BinEasyTier

Window {
    width: 1024
    height: 720
    visible: false

    PageContainer {
        objectName: "pageContainer"
        anchors.fill: parent
        currentIndex: 0
    }
}
